#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "http.h"
#include <windows.h>
#include "db.h"
#include "hash.h"
#include "register.h"
#include "login.h"
#include "session.h"
#include "lockout.h"
#include "account.h"
#include "dashboard.h"
#include "historyview.h"
#include "profile.h"
#include "deposit.h"
#include "withdraw.h"
#include "transfer.h"
#include "receipt.h"
#include "money.h"
#include "validate.h"
#include "form.h"
#include "template.h"

/* where the website files are, the frontend folder sits next to the backend folder */
#define FRONTEND "../frontend"
#define PORT 8080
#define MAX_VISITORS 50

/* the name of the wristband cookie */
#define COOKIE_NAME "sb_session"

/* the words shown when someone has made too many wrong tries */
#define PAYEE_LOCK_TEXT "Too many wrong account numbers. Please wait 15 minutes and try again."

/* how many visitors we are serving right now */
static volatile LONG busy = 0;

/* makes a page from a template file and sends it */
static void send_page(SOCKET client, int status, const char *file, const Swap *swaps, int count)
{
    int length = 0;
    char *page = template_render(FRONTEND, file, swaps, count, &length);

    if (page == NULL)
    {
        http_send_text(client, 500, "Page problem");
        return;
    }

    http_send(client, status, "text/html; charset=utf-8", page, length);
    free(page);
}

/* shows the error page with our own words and our own button */
static void send_error_page(SOCKET client, int status, const char *title, const char *text,
                            const char *backUrl, const char *backText)
{
    char code[8];
    Swap swaps[5];

    snprintf(code, sizeof(code), "%d", status);

    swaps[0].name = "code";
    swaps[0].value = code;
    swaps[1].name = "title";
    swaps[1].value = title;
    swaps[2].name = "text";
    swaps[2].value = text;
    swaps[3].name = "back_url";
    swaps[3].value = backUrl;
    swaps[4].name = "back_text";
    swaps[4].value = backText;

    send_page(client, status, "error.html", swaps, 5);
}

/* the pages that only a logged in person may open, capital letters don't matter on windows */
static int is_protected(const char *path)
{
    static const char *pages[] =
    {
        "/dashboard.html", "/deposit.html", "/withdraw.html", "/transfer.html",
        "/history.html", "/profile.html", "/receipt.html"
    };
    int i;

    for (i = 0; i < 7; i++)
    {
        if (_stricmp(path, pages[i]) == 0)
            return 1;
    }

    return 0;
}

/* looks at the wristband cookie, gives 1 and the user number if it is good, token gets the wristband code */
static int check_session(const HttpRequest *req, int *userId, char *token)
{
    Database db;
    int ok;

    if (!http_get_cookie(req, COOKIE_NAME, token, TOKEN_SIZE))
        return 0;

    if (!db_connect(&db))
        return 0;

    ok = session_check(&db, token, userId);
    db_disconnect(&db);
    return ok;
}

/* the safety token for forms, a scrambled mix of the wristband, nobody can make it without the wristband */
static void make_csrf(const char *sessionToken, char *out)
{
    char mix[100];

    snprintf(mix, sizeof(mix), "csrf:%s", sessionToken);

    if (!hash_token(mix, out))
        out[0] = '\0';
}

/* compares two texts without stopping at the first different letter, so the time can't give hints */
static int same_text(const char *a, const char *b)
{
    size_t lengthA = strlen(a);
    size_t lengthB = strlen(b);
    unsigned char diff = (lengthA != lengthB);
    size_t i;

    for (i = 0; i < lengthA && i < lengthB; i++)
        diff |= (unsigned char)(a[i] ^ b[i]);

    return diff == 0;
}

/* checks the safety token that came with the form, gives 1 if it is the right one */
static int csrf_ok(const char *sessionToken, const char *body)
{
    char expected[TOKEN_SIZE];
    char given[TOKEN_SIZE + 8];

    make_csrf(sessionToken, expected);

    if (expected[0] == '\0' || !form_get(body, "csrf", given, sizeof(given)))
        return 0;

    return same_text(expected, given);
}

/* gives 1 if the amount is at least the minimum, the amount was already checked by validate_amount */
static int at_least(const char *amount, double minimum)
{
    return strtod(amount, NULL) >= minimum;
}

/* tidies an amount: 25 becomes 25.00, 25.5 becomes 25.50, 007.50 becomes 7.50 */
static void normal_amount(const char *amount, char *out, int size)
{
    const char *dot;

    while (amount[0] == '0' && isdigit((unsigned char)amount[1]))
        amount++;

    dot = strchr(amount, '.');

    if (dot == NULL)
        snprintf(out, size, "%s.00", amount);
    else if (dot[1] != '\0' && dot[2] == '\0')
        snprintf(out, size, "%s0", amount);
    else
        snprintf(out, size, "%s", amount);
}

/* gets the name, account number and balance for the money pages, gives 1 if it worked */
static int load_account(int userId, AccountInfo *account, char *balanceText, int size)
{
    Database db;
    int ok;

    if (!db_connect(&db))
        return 0;

    ok = (account_get(&db, userId, account) == ACCOUNT_OK);
    db_disconnect(&db);

    if (ok)
        money_format(account->balance, balanceText, size);

    return ok;
}

/* shows deposit.html, withdraw.html or transfer.html with the real details, and a message if there is one.
   inShortBox says the message goes in the second error box (the not enough money one) */
static void send_money_page(SOCKET client, int status, int userId, const char *sessionToken,
                            const char *file, const char *errorText, int inShortBox)
{
    AccountInfo account;
    char balance[40];
    char name[110];
    char csrf[TOKEN_SIZE];
    Swap swaps[8];
    int showError = (errorText != NULL && !inShortBox);
    int showShort = (errorText != NULL && inShortBox);

    if (!load_account(userId, &account, balance, sizeof(balance)))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open this page. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    snprintf(name, sizeof(name), "%s %s", account.firstName, account.lastName);
    make_csrf(sessionToken, csrf);

    swaps[0].name = "csrf";
    swaps[0].value = csrf;
    swaps[1].name = "balance";
    swaps[1].value = balance;
    swaps[2].name = "name";
    swaps[2].value = name;
    swaps[3].name = "account_number";
    swaps[3].value = account.accountNumber;
    swaps[4].name = "error_hidden";
    swaps[4].value = showError ? "" : "hidden";
    swaps[5].name = "error_text";
    swaps[5].value = showError ? errorText : "";
    swaps[6].name = "short_hidden";
    swaps[6].value = showShort ? "" : "hidden";
    swaps[7].name = "short_text";
    swaps[7].value = showShort ? errorText : "";

    send_page(client, status, file, swaps, 8);
}

/* shows the check page before a transfer, the person must click confirm */
static void send_confirm_page(SOCKET client, const char *sessionToken, const char *recipient,
                              const char *payee, const char *amount, const char *description)
{
    char csrf[TOKEN_SIZE];
    char shown[40];
    Swap swaps[7];

    make_csrf(sessionToken, csrf);
    money_format(amount, shown, sizeof(shown));

    swaps[0].name = "csrf";
    swaps[0].value = csrf;
    swaps[1].name = "recipient";
    swaps[1].value = recipient;
    swaps[2].name = "payee_name";
    swaps[2].value = payee;
    swaps[3].name = "amount";
    swaps[3].value = amount;
    swaps[4].name = "amount_text";
    swaps[4].value = shown;
    swaps[5].name = "description";
    swaps[5].value = description;
    swaps[6].name = "note_text";
    swaps[6].value = description[0] != '\0' ? description : "None";

    send_page(client, 200, "transfer-confirm.html", swaps, 7);
}

/* checks the transfer details, gives the problem in words or NULL if all is fine */
static const char *transfer_problem(const char *recipient, const char *amount, const char *description)
{
    if (!validate_account_number(recipient))
        return "Enter a 10 digit account number.";

    if (!validate_amount(amount))
        return "Enter a valid amount, like 100 or 100.50.";

    if (!at_least(amount, 1.0))
        return "The minimum transfer is $1.00.";

    if (strlen(description) > 80)
        return "The description is too long. Use 80 characters or fewer.";

    return NULL;
}

/* gives 1 if this person made too many wrong account numbers in a row, if we can't check we say yes to be safe */
static int payee_locked(int userId)
{
    Database db;
    char key[20];
    int locked;

    snprintf(key, sizeof(key), "tr%d", userId);

    if (!db_connect(&db))
        return 1;

    locked = lockout_is_locked(&db, key);
    db_disconnect(&db);
    return locked != 0;
}

/* writes down one wrong account number for this person, a right one does not clear it,
   or someone could guess and then reset the count with a number they know */
static void payee_fail(int userId)
{
    Database db;
    char key[20];

    snprintf(key, sizeof(key), "tr%d", userId);

    if (db_connect(&db))
    {
        lockout_fail(&db, key);
        db_disconnect(&db);
    }
}

/* shows profile.html with the real details, and a red or green message if there is one */
static void send_profile_page(SOCKET client, int status, int userId, const char *sessionToken,
                              const char *errorText, const char *successText)
{
    Database db;
    ProfileData data;
    char csrf[TOKEN_SIZE];
    Swap swaps[10];
    int ok;

    if (!db_connect(&db))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your profile. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    ok = (profile_get(&db, userId, &data) == PROFILE_OK);
    db_disconnect(&db);

    if (!ok)
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your profile. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    make_csrf(sessionToken, csrf);

    swaps[0].name = "csrf";
    swaps[0].value = csrf;
    swaps[1].name = "name";
    swaps[1].value = data.name;
    swaps[2].name = "account_number";
    swaps[2].value = data.accountNumber;
    swaps[3].name = "email";
    swaps[3].value = data.email;
    swaps[4].name = "dob_text";
    swaps[4].value = data.dobText;
    swaps[5].name = "initials";
    swaps[5].value = data.initials;
    swaps[6].name = "error_hidden";
    swaps[6].value = errorText != NULL ? "" : "hidden";
    swaps[7].name = "error_text";
    swaps[7].value = errorText != NULL ? errorText : "";
    swaps[8].name = "success_hidden";
    swaps[8].value = successText != NULL ? "" : "hidden";
    swaps[9].name = "success_text";
    swaps[9].value = successText != NULL ? successText : "";

    send_page(client, status, "profile.html", swaps, 10);
}

/* the register form was sent, read the boxes and make the account */
static void handle_register(SOCKET client, HttpRequest *req)
{
    char first[64];
    char middle[64];
    char last[64];
    char dob[16];
    char email[128];
    char password[512];
    char again[512];
    char terms[8];
    char account[11];
    Database db;
    Swap swap;
    int result;

    /* read the boxes, a box that is missing or too big just stays empty */
    form_get(req->body, "first_name", first, sizeof(first));
    form_get(req->body, "middle_name", middle, sizeof(middle));
    form_get(req->body, "last_name", last, sizeof(last));
    form_get(req->body, "dob", dob, sizeof(dob));
    form_get(req->body, "email", email, sizeof(email));
    form_get(req->body, "password", password, sizeof(password));
    form_get(req->body, "confirm_password", again, sizeof(again));
    form_get(req->body, "terms", terms, sizeof(terms));

    /* the password is inside the request too, so we wipe the request */
    memset(req->body, 0, sizeof(req->body));

    if (strcmp(terms, "yes") != 0)
    {
        send_error_page(client, 400, "Please agree to the terms",
                        "You need to agree to the Terms and Conditions to create an account.",
                        "register.html", "Back to Register");
    }
    else if (strcmp(password, again) != 0)
    {
        send_error_page(client, 400, "Passwords do not match",
                        "The two passwords are not the same. Please try again.",
                        "register.html", "Back to Register");
    }
    else if (strlen(first) > 40 || strlen(middle) > 40 || strlen(last) > 40 || strlen(email) > 100)
    {
        send_error_page(client, 400, "Something is too long",
                        "A name or your email is too long. Please shorten it and try again.",
                        "register.html", "Back to Register");
    }
    else if (!db_connect(&db))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not create your account. Please try again later.",
                        "index.html", "Go Home");
    }
    else
    {
        result = register_user(&db, first, middle, last, dob, email, password, account);
        db_disconnect(&db);

        if (result == REGISTER_OK)
        {
            swap.name = "account_number";
            swap.value = account;
            send_page(client, 200, "registered.html", &swap, 1);
        }
        else if (result == REGISTER_UNDERAGE)
        {
            send_error_page(client, 400, "You must be 18 or older",
                            "You must be 18 or older to create a SmartBank account.",
                            "register.html", "Back to Register");
        }
        else if (result == REGISTER_EMAIL_TAKEN)
        {
            send_error_page(client, 409, "Email already used",
                            "An account with that email already exists. Try logging in instead.",
                            "login.html", "Log in");
        }
        else if (result == REGISTER_BAD_INPUT)
        {
            send_error_page(client, 400, "Check your details",
                            "Some details are not valid. Check your names, email, date of birth and password, then try again.",
                            "register.html", "Back to Register");
        }
        else
        {
            send_error_page(client, 500, "Something went wrong",
                            "We could not create your account. Please try again later.",
                            "index.html", "Go Home");
        }
    }

    /* we don't need the passwords any more */
    memset(password, 0, sizeof(password));
    memset(again, 0, sizeof(again));
}

/* the login form was sent, check the account number and password, then hand out a wristband */
static void handle_login(SOCKET client, HttpRequest *req)
{
    char account[16];
    char password[512];
    char token[TOKEN_SIZE];
    char cookie[200];
    Database db;
    LoginInfo info;
    int result;

    /* read the boxes, a box that is missing or too big just stays empty */
    form_get(req->body, "account", account, sizeof(account));
    form_get(req->body, "password", password, sizeof(password));

    /* the password is inside the request too, so we wipe the request */
    memset(req->body, 0, sizeof(req->body));

    if (!db_connect(&db))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not log you in. Please try again later.",
                        "login.html", "Back to Login");
    }
    else
    {
        result = login_by_account(&db, account, password, &info);

        if (result == LOGIN_OK)
        {
            if (session_create(&db, info.userId, token, sizeof(token)))
            {
                /* HttpOnly means no script can read it, SameSite=Strict means other sites can't use it */
                snprintf(cookie, sizeof(cookie), "%s=%s; Path=/; HttpOnly; SameSite=Strict", COOKIE_NAME, token);
                http_redirect(client, "/dashboard.html", cookie);
            }
            else
            {
                send_error_page(client, 500, "Something went wrong",
                                "We could not log you in. Please try again later.",
                                "login.html", "Back to Login");
            }
        }
        else if (result == LOGIN_WRONG)
        {
            send_error_page(client, 401, "Wrong details",
                            "The account number or password is wrong. Please try again.",
                            "login.html", "Back to Login");
        }
        else if (result == LOGIN_LOCKED)
        {
            send_error_page(client, 429, "Too many tries",
                            "Too many wrong tries. Please wait 15 minutes and try again.",
                            "login.html", "Back to Login");
        }
        else if (result == LOGIN_INACTIVE)
        {
            send_error_page(client, 403, "Account not active",
                            "This account is not active. Please contact SmartBank.",
                            "index.html", "Go Home");
        }
        else
        {
            send_error_page(client, 500, "Something went wrong",
                            "We could not log you in. Please try again later.",
                            "login.html", "Back to Login");
        }

        db_disconnect(&db);
    }

    memset(password, 0, sizeof(password));
}

/* throws the wristband away and tells the browser to forget the cookie.
   the link on the pages carries the safety token, a link from another website does not have it, so it does nothing */
static void handle_logout(SOCKET client, const HttpRequest *req)
{
    Database db;
    char token[TOKEN_SIZE];
    char expected[TOKEN_SIZE];
    char given[TOKEN_SIZE + 8];

    /* no wristband, nothing to throw away */
    if (!http_get_cookie(req, COOKIE_NAME, token, sizeof(token)))
    {
        http_redirect(client, "/index.html", NULL);
        return;
    }

    /* the token on the link must match this wristband */
    make_csrf(token, expected);

    if (expected[0] == '\0' || !form_get(req->query, "t", given, sizeof(given)) || !same_text(expected, given))
    {
        http_redirect(client, "/dashboard.html", NULL);
        return;
    }

    if (db_connect(&db))
    {
        session_destroy(&db, token);
        db_disconnect(&db);
    }

    http_redirect(client, "/index.html", COOKIE_NAME "=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
}

/* the dashboard, C reads the real details for the logged in person and fills them into the page */
static void handle_dashboard(SOCKET client, int userId, const char *token)
{
    Database db;
    DashboardData data;
    char csrf[TOKEN_SIZE];
    Swap swaps[6];
    int result;

    if (!db_connect(&db))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your dashboard. Please try again later.",
                        "login.html", "Back to Login");
        return;
    }

    result = dashboard_get(&db, userId, &data);
    db_disconnect(&db);

    if (result != DASHBOARD_OK)
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your dashboard. Please try again later.",
                        "login.html", "Back to Login");
        return;
    }

    make_csrf(token, csrf);

    swaps[0].name = "name";
    swaps[0].value = data.name;
    swaps[1].name = "account_number";
    swaps[1].value = data.accountNumber;
    swaps[2].name = "balance";
    swaps[2].value = data.balance;
    swaps[3].name = "balance_raw";
    swaps[3].value = data.balanceRaw;
    swaps[4].name = "html_rows";
    swaps[4].value = data.rows;
    swaps[5].name = "csrf";
    swaps[5].value = csrf;

    send_page(client, 200, "dashboard.html", swaps, 6);
}

/* the deposit or withdraw form was sent */
static void handle_money(SOCKET client, const HttpRequest *req, int userId, const char *token, int isDeposit)
{
    char amount[32];
    char location[64];
    const char *file = isDeposit ? "deposit.html" : "withdraw.html";
    const char *message = NULL;
    int inShortBox = 0;
    int tid = 0;
    Database db;

    form_get(req->body, "amount", amount, sizeof(amount));

    /* the safety token must match, if not the form did not come from our own page */
    if (!csrf_ok(token, req->body))
    {
        send_error_page(client, 403, "Please try again",
                        "This form has expired. Open the page again and try once more.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    if (!validate_amount(amount))
    {
        message = "Enter a valid amount, like 100 or 100.50.";
    }
    else if (!at_least(amount, 10.0))
    {
        message = isDeposit ? "The minimum deposit is $10.00." : "The minimum withdrawal is $10.00.";
    }
    else if (!db_connect(&db))
    {
        message = "Something went wrong. Please try again.";
    }
    else
    {
        if (isDeposit)
        {
            DepositResult r;
            int result = deposit_money(&db, userId, amount, "", &r);

            if (result == DEPOSIT_OK)
                tid = r.transactionId;
            else if (result == DEPOSIT_BAD_INPUT)
                message = "Enter a valid amount, like 100 or 100.50.";
            else if (result == DEPOSIT_NO_ACCOUNT)
                message = "We could not find an active account for you.";
            else
                message = "Something went wrong. Please try again.";
        }
        else
        {
            WithdrawResult r;
            int result = withdraw_money(&db, userId, amount, "", &r);

            if (result == WITHDRAW_OK)
            {
                tid = r.transactionId;
            }
            else if (result == WITHDRAW_NOT_ENOUGH)
            {
                message = "You do not have enough money for this withdrawal.";
                inShortBox = 1;
            }
            else if (result == WITHDRAW_BAD_INPUT)
                message = "Enter a valid amount, like 100 or 100.50.";
            else if (result == WITHDRAW_NO_ACCOUNT)
                message = "We could not find an active account for you.";
            else
                message = "Something went wrong. Please try again.";
        }

        db_disconnect(&db);
    }

    if (message == NULL)
    {
        /* it worked, show the receipt, going to another page also stops a refresh from paying twice */
        snprintf(location, sizeof(location), "/receipt.html?id=%d", tid);
        http_redirect(client, location, NULL);
    }
    else
    {
        send_money_page(client, 400, userId, token, file, message, inShortBox);
    }
}

/* the transfer form was sent, we check who is getting the money and ask the person to confirm */
static void handle_transfer_start(SOCKET client, const HttpRequest *req, int userId, const char *token)
{
    char recipient[16];
    char amount[32];
    char description[512];
    char clean[40];
    char balance[40];
    char payee[110];
    AccountInfo account;
    Database db;
    const char *problem;
    int found;

    form_get(req->body, "recipient", recipient, sizeof(recipient));
    form_get(req->body, "amount", amount, sizeof(amount));
    form_get(req->body, "description", description, sizeof(description));

    if (!csrf_ok(token, req->body))
    {
        send_error_page(client, 403, "Please try again",
                        "This form has expired. Open the page again and try once more.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    problem = transfer_problem(recipient, amount, description);

    if (problem != NULL)
    {
        send_money_page(client, 400, userId, token, "transfer.html", problem, 0);
        return;
    }

    /* nobody can send money to their own account */
    if (!load_account(userId, &account, balance, sizeof(balance)))
    {
        send_money_page(client, 500, userId, token, "transfer.html", "Something went wrong. Please try again.", 0);
        return;
    }

    if (strcmp(recipient, account.accountNumber) == 0)
    {
        send_money_page(client, 400, userId, token, "transfer.html", "You can't send money to your own account.", 0);
        return;
    }

    /* too many wrong account numbers in a row, the person must wait */
    if (payee_locked(userId))
    {
        send_money_page(client, 429, userId, token, "transfer.html", PAYEE_LOCK_TEXT, 0);
        return;
    }

    /* find out who owns the account, only an active account can be paid */
    if (!db_connect(&db))
    {
        send_money_page(client, 500, userId, token, "transfer.html", "Something went wrong. Please try again.", 0);
        return;
    }

    found = account_find_payee(&db, recipient, payee, sizeof(payee));
    db_disconnect(&db);

    if (found == 0)
    {
        payee_fail(userId);
        send_money_page(client, 400, userId, token, "transfer.html",
                        "We could not find an active account with that number.", 0);
        return;
    }

    if (found < 0)
    {
        send_money_page(client, 500, userId, token, "transfer.html", "Something went wrong. Please try again.", 0);
        return;
    }

    normal_amount(amount, clean, sizeof(clean));
    send_confirm_page(client, token, recipient, payee, clean, description);
}

/* the person clicked confirm, now the money really moves */
static void handle_transfer_confirm(SOCKET client, const HttpRequest *req, int userId, const char *token)
{
    char recipient[16];
    char amount[32];
    char description[512];
    char location[64];
    const char *message = NULL;
    TransferResult r;
    Database db;
    int result;

    form_get(req->body, "recipient", recipient, sizeof(recipient));
    form_get(req->body, "amount", amount, sizeof(amount));
    form_get(req->body, "description", description, sizeof(description));

    if (!csrf_ok(token, req->body))
    {
        send_error_page(client, 403, "Please try again",
                        "This form has expired. Open the page again and try once more.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    /* the hidden boxes could have been changed, so we check everything again */
    message = transfer_problem(recipient, amount, description);

    /* someone could skip the first page and guess account numbers here, so the lock counts here too */
    if (message == NULL && payee_locked(userId))
        message = PAYEE_LOCK_TEXT;

    if (message == NULL)
    {
        if (!db_connect(&db))
        {
            message = "Something went wrong. Please try again.";
        }
        else
        {
            result = transfer_money(&db, userId, recipient, amount, description, &r);
            db_disconnect(&db);

            if (result == TRANSFER_OK)
            {
                snprintf(location, sizeof(location), "/receipt.html?id=%d", r.transactionId);
            }
            else if (result == TRANSFER_BAD_INPUT)
            {
                message = "Check the account number and the amount.";
            }
            else if (result == TRANSFER_NO_ACCOUNT)
            {
                message = "We could not find an active account for you.";
            }
            else if (result == TRANSFER_NOT_ENOUGH)
            {
                message = "You do not have enough money for this transfer.";
            }
            else if (result == TRANSFER_NO_RECEIVER)
            {
                message = "We could not find an active account with that number.";
                payee_fail(userId);
            }
            else if (result == TRANSFER_SAME_ACCOUNT)
            {
                message = "You can't send money to your own account.";
            }
            else
            {
                message = "Something went wrong. Please try again.";
            }
        }
    }

    if (message == NULL)
        http_redirect(client, location, NULL);
    else
        send_money_page(client, 400, userId, token, "transfer.html", message, 0);
}

/* shows one receipt, but only if it belongs to the logged in person */
static void handle_receipt(SOCKET client, const HttpRequest *req, int userId)
{
    char idText[16];
    char ref[24];
    char shown[40];
    char parties[3200];
    char fromName[700];
    char fromAccount[700];
    char toName[700];
    char toAccount[700];
    const char *fromN;
    const char *fromA;
    const char *toN;
    const char *toA;
    Swap swaps[5];
    Receipt r;
    Database db;
    char *end;
    long id;
    int result;

    if (!form_get(req->query, "id", idText, sizeof(idText)))
    {
        send_error_page(client, 404, "Receipt not found", "We could not find that receipt.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    id = strtol(idText, &end, 10);

    if (*end != '\0' || id < 1 || id > 2000000000L)
    {
        send_error_page(client, 404, "Receipt not found", "We could not find that receipt.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    if (!db_connect(&db))
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open the receipt. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    result = receipt_get(&db, userId, (int)id, &r);
    db_disconnect(&db);

    /* not found and not yours give the same answer */
    if (result == RECEIPT_NOT_FOUND)
    {
        send_error_page(client, 404, "Receipt not found", "We could not find that receipt.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    if (result != RECEIPT_OK)
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open the receipt. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    /* only a transfer has a From and a To, a deposit or withdrawal leaves them out */
    parties[0] = '\0';

    if (strcmp(r.type, "Transfer") == 0 && r.otherAccount[0] != '\0')
    {
        if (strcmp(r.direction, "Out") == 0)
        {
            fromN = r.myName;
            fromA = r.myAccount;
            toN = r.otherName;
            toA = r.otherAccount;
        }
        else
        {
            fromN = r.otherName;
            fromA = r.otherAccount;
            toN = r.myName;
            toA = r.myAccount;
        }

        /* the rows are built by C from fixed pieces, the names are made safe first */
        if (!template_escape(fromN, fromName, sizeof(fromName)) ||
            !template_escape(fromA, fromAccount, sizeof(fromAccount)) ||
            !template_escape(toN, toName, sizeof(toName)) ||
            !template_escape(toA, toAccount, sizeof(toAccount)))
        {
            send_error_page(client, 500, "Something went wrong",
                            "We could not open the receipt. Please try again later.",
                            "dashboard.html", "Back to Dashboard");
            return;
        }

        snprintf(parties, sizeof(parties),
                 "<div><dt>From</dt><dd id=\"receipt-from\">%s, %s</dd></div>\n"
                 "<div><dt>To</dt><dd id=\"receipt-to\">%s, %s</dd></div>\n",
                 fromName, fromAccount, toName, toAccount);
    }

    snprintf(ref, sizeof(ref), "TXN-%ld", 100000L + r.transactionId);
    money_format(r.amount, shown, sizeof(shown));

    swaps[0].name = "ref";
    swaps[0].value = ref;
    swaps[1].name = "type";
    swaps[1].value = r.type;
    swaps[2].name = "amount_text";
    swaps[2].value = shown;
    swaps[3].name = "date";
    swaps[3].value = r.date;
    swaps[4].name = "html_parties";
    swaps[4].value = parties;

    send_page(client, 200, "receipt.html", swaps, 5);
}

/* the history page, C reads the newest records for the logged in person and fills them into the page.
   the search and the filter on the page are done by the page's own script */
static void handle_history(SOCKET client, int userId, const char *token)
{
    Database db;
    Swap swaps[2];
    char csrf[TOKEN_SIZE];
    char *rows;
    int result;

    /* the rows are big, so we ask for the room instead of putting them on the small stack */
    rows = malloc(HISTORYVIEW_BYTES);

    if (rows == NULL)
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your history. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    if (!db_connect(&db))
    {
        free(rows);
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your history. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    result = history_rows(&db, userId, rows, HISTORYVIEW_BYTES);
    db_disconnect(&db);

    if (result != HISTORYVIEW_OK)
    {
        free(rows);
        send_error_page(client, 500, "Something went wrong",
                        "We could not open your history. Please try again later.",
                        "dashboard.html", "Back to Dashboard");
        return;
    }

    make_csrf(token, csrf);

    swaps[0].name = "html_rows";
    swaps[0].value = rows;
    swaps[1].name = "csrf";
    swaps[1].value = csrf;

    send_page(client, 200, "history.html", swaps, 2);
    free(rows);
}

/* the change password form was sent */
static void handle_password(SOCKET client, HttpRequest *req, int userId, const char *token)
{
    char current[512];
    char fresh[512];
    char again[512];
    Database db;
    const char *message = NULL;
    int tokenGood;
    int done = 0;
    int result;

    /* check the safety token before we wipe the request */
    tokenGood = csrf_ok(token, req->body);

    form_get(req->body, "current_password", current, sizeof(current));
    form_get(req->body, "new_password", fresh, sizeof(fresh));
    form_get(req->body, "confirm_password", again, sizeof(again));

    /* the passwords are inside the request too, so we wipe the request */
    memset(req->body, 0, sizeof(req->body));

    if (!tokenGood)
    {
        send_error_page(client, 403, "Please try again",
                        "This form has expired. Open the page again and try once more.",
                        "dashboard.html", "Back to Dashboard");
    }
    else
    {
        if (strcmp(fresh, again) != 0)
        {
            message = "The two new passwords are not the same.";
        }
        else if (strlen(fresh) > 100)
        {
            message = "Your new password is too long. Use 100 characters or fewer.";
        }
        else if (!db_connect(&db))
        {
            message = "Something went wrong. Please try again.";
        }
        else
        {
            result = profile_change_password(&db, userId, current, fresh, token);
            db_disconnect(&db);

            if (result == PROFILE_OK)
                done = 1;
            else if (result == PROFILE_WRONG_CURRENT)
                message = "Your current password is wrong.";
            else if (result == PROFILE_LOCKED)
                message = "Too many wrong tries. Please wait 15 minutes and try again.";
            else if (result == PROFILE_WEAK)
                message = "Your new password does not meet the requirements.";
            else if (result == PROFILE_SAME)
                message = "Your new password must be different from your current password.";
            else
                message = "Something went wrong. Please try again.";
        }

        /* on success we send the person to the profile page, so a refresh can't change it twice */
        if (done)
            http_redirect(client, "/profile.html?saved=1", NULL);
        else
            send_profile_page(client, 400, userId, token, message, NULL);
    }

    /* we don't need the passwords any more */
    memset(current, 0, sizeof(current));
    memset(fresh, 0, sizeof(fresh));
    memset(again, 0, sizeof(again));
}

/* someone asked for a page */
static void handle_get(SOCKET client, const HttpRequest *req)
{
    int userId;
    int status;
    char token[TOKEN_SIZE];

    /* these pages are made by C, nobody can open the empty version */
    if (_stricmp(req->path, "/error.html") == 0 || _stricmp(req->path, "/registered.html") == 0 ||
        _stricmp(req->path, "/transfer-confirm.html") == 0)
    {
        send_error_page(client, 404, "Page not found",
                        "That page does not exist. Check the address or log in.",
                        "login.html", "Log in");
        return;
    }

    if (_stricmp(req->path, "/logout") == 0)
    {
        handle_logout(client, req);
        return;
    }

    if (is_protected(req->path))
    {
        /* the private pages need a good wristband, if not we send the person to the login page */
        if (!check_session(req, &userId, token))
        {
            http_redirect(client, "/login.html", NULL);
            return;
        }

        /* these pages are made by C with the real details, the user number comes from the wristband */
        if (_stricmp(req->path, "/dashboard.html") == 0)
        {
            handle_dashboard(client, userId, token);
            return;
        }

        if (_stricmp(req->path, "/deposit.html") == 0)
        {
            send_money_page(client, 200, userId, token, "deposit.html", NULL, 0);
            return;
        }

        if (_stricmp(req->path, "/withdraw.html") == 0)
        {
            send_money_page(client, 200, userId, token, "withdraw.html", NULL, 0);
            return;
        }

        if (_stricmp(req->path, "/transfer.html") == 0)
        {
            send_money_page(client, 200, userId, token, "transfer.html", NULL, 0);
            return;
        }

        if (_stricmp(req->path, "/receipt.html") == 0)
        {
            handle_receipt(client, req, userId);
            return;
        }

        if (_stricmp(req->path, "/history.html") == 0)
        {
            handle_history(client, userId, token);
            return;
        }

        if (_stricmp(req->path, "/profile.html") == 0)
        {
            char saved[4];
            int justSaved = form_get(req->query, "saved", saved, sizeof(saved)) && strcmp(saved, "1") == 0;

            send_profile_page(client, 200, userId, token, NULL,
                              justSaved ? "Your password has been changed. Any other place you were logged in has been logged out." : NULL);
            return;
        }
    }

    /* everything else is a plain file, if it is missing we show our own error page */
    status = http_send_file(client, FRONTEND, req->path);

    if (status == 404)
    {
        send_error_page(client, 404, "Page not found",
                        "That page does not exist. Check the address and try again.",
                        "index.html", "Go Home");
    }
    else if (status != 200)
    {
        send_error_page(client, 500, "Something went wrong",
                        "We could not open that page. Please try again later.",
                        "index.html", "Go Home");
    }
}

/* someone sent a form */
static void handle_post(SOCKET client, HttpRequest *req)
{
    int userId;
    char token[TOKEN_SIZE];

    if (strcmp(req->path, "/register") == 0)
    {
        handle_register(client, req);
        return;
    }

    if (strcmp(req->path, "/login") == 0)
    {
        handle_login(client, req);
        return;
    }

    /* the money forms and the password form are only for people with a good wristband */
    if (strcmp(req->path, "/deposit") == 0 || strcmp(req->path, "/withdraw") == 0 ||
        strcmp(req->path, "/transfer") == 0 || strcmp(req->path, "/confirm-transfer") == 0 ||
        strcmp(req->path, "/change-password") == 0)
    {
        if (!check_session(req, &userId, token))
        {
            http_redirect(client, "/login.html", NULL);
            return;
        }

        if (strcmp(req->path, "/deposit") == 0)
            handle_money(client, req, userId, token, 1);
        else if (strcmp(req->path, "/withdraw") == 0)
            handle_money(client, req, userId, token, 0);
        else if (strcmp(req->path, "/transfer") == 0)
            handle_transfer_start(client, req, userId, token);
        else if (strcmp(req->path, "/confirm-transfer") == 0)
            handle_transfer_confirm(client, req, userId, token);
        else
            handle_password(client, req, userId, token);

        return;
    }

    http_send_text(client, 405, "That does not work here");
}

/* this runs once for every visitor, each visitor gets their own helper */
static DWORD WINAPI handle_client(LPVOID arg)
{
    SOCKET client = (SOCKET)(UINT_PTR)arg;
    HttpRequest req;

    if (!http_read_request(client, &req))
        http_send_text(client, 400, "Bad request");
    else if (strcmp(req.method, "GET") == 0)
        handle_get(client, &req);
    else if (strcmp(req.method, "POST") == 0)
        handle_post(client, &req);
    else
        http_send_text(client, 405, "That does not work here");

    memset(&req, 0, sizeof(req));
    closesocket(client);
    InterlockedDecrement(&busy);
    return 0;
}

int main(void)
{
    SOCKET server;
    SOCKET client;
    HANDLE thread;

    /* open the door */
    server = http_start(PORT);

    if (server == INVALID_SOCKET)
    {
        printf("Could not start the server. Is port %d already in use?\n", PORT);
        return 1;
    }

    printf("SmartBank is running. Open http://localhost:%d in your browser.\n", PORT);
    printf("Press Ctrl+C to stop.\n\n");

    /* wait for visitors, forever */
    while (1)
    {
        client = accept(server, NULL, NULL);

        if (client == INVALID_SOCKET)
            continue;

        /* too many visitors at once, ask them to come back later */
        if (busy >= MAX_VISITORS)
        {
            http_send_text(client, 503, "Too busy, try again");
            closesocket(client);
            continue;
        }

        /* give this visitor their own helper */
        InterlockedIncrement(&busy);
        thread = CreateThread(NULL, 0, handle_client, (LPVOID)(UINT_PTR)client, 0, NULL);

        if (thread == NULL)
        {
            InterlockedDecrement(&busy);
            closesocket(client);
        }
        else
        {
            CloseHandle(thread);
        }
    }

    return 0;
}