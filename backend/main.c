#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include "db.h"
#include "register.h"
#include "login.h"
#include "account.h"
#include "deposit.h"
#include "withdraw.h"
#include "transfer.h"
#include "history.h"
#include "receipt.h"

/* reads one line of typing, takes off the enter key and throws away anything too long */
static void read_line(const char *question, char *buffer, int size)
{
    int c;

    printf("%s", question);

    if (fgets(buffer, size, stdin) == NULL)
    {
        buffer[0] = '\0';
        return;
    }

    /* no enter key in the buffer means they typed too much, so we throw the rest away */
    if (strchr(buffer, '\n') == NULL)
    {
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }

    buffer[strcspn(buffer, "\n")] = '\0';
}

/* reads a password without showing it on the screen */
static void read_password(const char *question, char *buffer, int size)
{
    int i = 0;
    int c;

    printf("%s", question);

    while (1)
    {
        c = _getch();

        /* enter key, we're done */
        if (c == '\r' || c == '\n')
            break;

        /* arrow keys and other special keys send two codes, we skip both */
        if (c == 0 || c == 224)
        {
            _getch();
            continue;
        }

        /* backspace removes the last letter */
        if (c == '\b')
        {
            if (i > 0)
                i--;
            continue;
        }

        if (i < size - 1)
            buffer[i++] = (char)c;
    }

    buffer[i] = '\0';
    printf("\n");
}

/* reads a whole number, gives -1 if what was typed isn't a number */
static int read_number(const char *question)
{
    char text[200];
    char *end;
    long value;

    read_line(question, text, sizeof(text));

    if (text[0] == '\0')
        return -1;

    value = strtol(text, &end, 10);

    if (*end != '\0' || value < 0 || value > 1000000)
        return -1;

    return (int)value;
}

/* prints a receipt like on paper */
static void print_receipt(const Receipt *r)
{
    printf("\n---------- RECEIPT ----------\n");
    printf("Receipt no:    %d\n", r->transactionId);
    printf("Type:          %s (%s)\n", r->type, r->direction);
    printf("Amount:        %s\n", r->amount);
    printf("Date:          %s\n", r->date);
    printf("Your account:  %s\n", r->myAccount);

    if (r->otherAccount[0] != '\0')
        printf("Other account: %s\n", r->otherAccount);

    if (r->description[0] != '\0')
        printf("Note:          %s\n", r->description);

    printf("Status:        %s\n", r->status);
    printf("-----------------------------\n");
}

/* asks for the details and makes a new customer */
static void do_register(Database *db)
{
    char first[200];
    char middle[200];
    char last[200];
    char dob[200];
    char email[200];
    char password[200];
    char again[200];
    char account[11];
    int result;

    read_line("First name: ", first, sizeof(first));
    read_line("Middle name (press enter to skip): ", middle, sizeof(middle));
    read_line("Last name: ", last, sizeof(last));
    read_line("Date of birth (YYYY-MM-DD): ", dob, sizeof(dob));
    read_line("Email: ", email, sizeof(email));
    read_password("Password: ", password, sizeof(password));
    read_password("Type the password again: ", again, sizeof(again));

    /* both passwords must be the same */
    if (strcmp(password, again) != 0)
    {
        printf("The two passwords are not the same.\n");
        memset(password, 0, sizeof(password));
        memset(again, 0, sizeof(again));
        return;
    }

    result = register_user(db, first, middle, last, dob, email, password, account);

    /* wipe the passwords from memory, we don't need them any more */
    memset(password, 0, sizeof(password));
    memset(again, 0, sizeof(again));

    if (result == REGISTER_OK)
        printf("Done! Your account number is %s. You can log in now.\n", account);
    else if (result == REGISTER_BAD_INPUT)
        printf("Some details are not valid. The date must look like 1998-05-20, and the password needs 8 or more letters with a capital, a number and a sign.\n");
    else if (result == REGISTER_UNDERAGE)
        printf("You must be 18 or older.\n");
    else if (result == REGISTER_EMAIL_TAKEN)
        printf("That email is already used.\n");
    else
        printf("Something went wrong.\n");
}

/* asks for the email and password, gives 1 if logged in, 0 if not, -1 if too many wrong tries */
static int do_login(Database *db, LoginInfo *me)
{
    static int wrongTries = 0;
    char email[200];
    char password[200];
    AccountInfo account;
    int result;

    read_line("Email: ", email, sizeof(email));
    read_password("Password: ", password, sizeof(password));

    result = login_user(db, email, password, me);

    /* wipe the password from memory */
    memset(password, 0, sizeof(password));

    if (result == LOGIN_OK)
    {
        wrongTries = 0;

        if (account_get(db, me->userId, &account) == ACCOUNT_OK)
            printf("\nWelcome, %s!\n", account.firstName);

        return 1;
    }

    if (result == LOGIN_WRONG)
    {
        wrongTries++;
        printf("Wrong email or password.\n");

        /* after 5 wrong tries the program closes */
        if (wrongTries >= 5)
        {
            printf("Too many wrong tries. The program will close.\n");
            return -1;
        }
    }
    else if (result == LOGIN_INACTIVE)
        printf("This account is not active.\n");
    else
        printf("Something went wrong.\n");

    return 0;
}

/* shows the dashboard details */
static void do_account(Database *db, const LoginInfo *me)
{
    AccountInfo a;

    if (account_get(db, me->userId, &a) == ACCOUNT_OK)
    {
        printf("\nName:    %s %s\n", a.firstName, a.lastName);
        printf("Account: %s\n", a.accountNumber);
        printf("Balance: %s\n", a.balance);
        printf("Status:  %s\n", a.status);
    }
    else
        printf("Could not get your account.\n");
}

/* puts money in */
static void do_deposit(Database *db, const LoginInfo *me)
{
    char amount[200];
    char note[200];
    DepositResult r;
    int result;

    read_line("Amount: ", amount, sizeof(amount));
    read_line("Note (press enter to skip): ", note, sizeof(note));

    result = deposit_money(db, me->userId, amount, note, &r);

    if (result == DEPOSIT_OK)
        printf("Done. New balance: %s (receipt number %d)\n", r.newBalance, r.transactionId);
    else if (result == DEPOSIT_BAD_INPUT)
        printf("That amount or note is not valid. Use numbers like 25 or 25.50.\n");
    else if (result == DEPOSIT_NO_ACCOUNT)
        printf("No active account found.\n");
    else
        printf("Something went wrong.\n");
}

/* takes money out */
static void do_withdraw(Database *db, const LoginInfo *me)
{
    char amount[200];
    char note[200];
    WithdrawResult r;
    int result;

    read_line("Amount: ", amount, sizeof(amount));
    read_line("Note (press enter to skip): ", note, sizeof(note));

    result = withdraw_money(db, me->userId, amount, note, &r);

    if (result == WITHDRAW_OK)
        printf("Done. New balance: %s (receipt number %d)\n", r.newBalance, r.transactionId);
    else if (result == WITHDRAW_BAD_INPUT)
        printf("That amount or note is not valid. Use numbers like 25 or 25.50.\n");
    else if (result == WITHDRAW_NO_ACCOUNT)
        printf("No active account found.\n");
    else if (result == WITHDRAW_NOT_ENOUGH)
        printf("Not enough money.\n");
    else
        printf("Something went wrong.\n");
}

/* sends money to another account, asks "are you sure" first */
static void do_transfer(Database *db, const LoginInfo *me)
{
    char to[200];
    char amount[200];
    char note[200];
    char sure[200];
    TransferResult r;
    int result;

    read_line("Send to account number: ", to, sizeof(to));
    read_line("Amount: ", amount, sizeof(amount));
    read_line("Note (press enter to skip): ", note, sizeof(note));

    /* a check before the money moves, so a typing mistake doesn't cost anything */
    printf("You are about to send %s to account %s.\n", amount, to);
    read_line("Type yes to confirm: ", sure, sizeof(sure));

    if (strcmp(sure, "yes") != 0)
    {
        printf("Cancelled. No money was sent.\n");
        return;
    }

    result = transfer_money(db, me->userId, to, amount, note, &r);

    if (result == TRANSFER_OK)
        printf("Sent. New balance: %s (receipt number %d)\n", r.newBalance, r.transactionId);
    else if (result == TRANSFER_BAD_INPUT)
        printf("That account number or amount is not valid. An account number is 10 digits.\n");
    else if (result == TRANSFER_NO_ACCOUNT)
        printf("No active account found.\n");
    else if (result == TRANSFER_NOT_ENOUGH)
        printf("Not enough money.\n");
    else if (result == TRANSFER_NO_RECEIVER)
        printf("That account was not found.\n");
    else if (result == TRANSFER_SAME_ACCOUNT)
        printf("You can't send money to your own account.\n");
    else
        printf("Something went wrong.\n");
}

/* shows the last 10 records, newest first */
static void do_history(Database *db, const LoginInfo *me)
{
    static HistoryItem items[HISTORY_MAX];
    int count;
    int i;

    if (history_get(db, me->userId, 10, items, &count) != HISTORY_OK)
    {
        printf("Something went wrong.\n");
        return;
    }

    if (count == 0)
    {
        printf("No records yet.\n");
        return;
    }

    printf("\nNo  Type       Dir    Amount  Date                 Other       Note\n");

    for (i = 0; i < count; i++)
    {
        printf("%-3d %-10s %-3s %9s  %s  %-10s  %s\n",
               items[i].transactionId, items[i].type, items[i].direction,
               items[i].amount, items[i].date, items[i].otherAccount,
               items[i].description);
    }
}

/* shows one receipt */
static void do_receipt(Database *db, const LoginInfo *me)
{
    Receipt r;
    int number;
    int result;

    number = read_number("Receipt number: ");

    if (number < 0)
    {
        printf("That is not a number.\n");
        return;
    }

    result = receipt_get(db, me->userId, number, &r);

    if (result == RECEIPT_OK)
        print_receipt(&r);
    else if (result == RECEIPT_NOT_FOUND)
        printf("Receipt not found.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo me;
    int loggedIn = 0;
    int running = 1;
    int choice;
    int answer;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    printf("Welcome to SmartBank\n");

    while (running)
    {
        if (!loggedIn)
        {
            /* the menu for someone who is not logged in, nothing about money is here */
            printf("\n1. Register\n2. Log in\n0. Exit\n");
            choice = read_number("Choose: ");

            if (choice == 1)
                do_register(&db);
            else if (choice == 2)
            {
                answer = do_login(&db, &me);

                if (answer == 1)
                    loggedIn = 1;
                else if (answer == -1)
                    running = 0;
            }
            else if (choice == 0)
                running = 0;
            else
                printf("Please type one of the numbers in the menu.\n");
        }
        else
        {
            /* the menu for a logged in person */
            printf("\n1. My account\n2. Deposit\n3. Withdraw\n4. Transfer\n5. History\n6. Receipt\n7. Log out\n0. Exit\n");
            choice = read_number("Choose: ");

            if (choice == 1)
                do_account(&db, &me);
            else if (choice == 2)
                do_deposit(&db, &me);
            else if (choice == 3)
                do_withdraw(&db, &me);
            else if (choice == 4)
                do_transfer(&db, &me);
            else if (choice == 5)
                do_history(&db, &me);
            else if (choice == 6)
                do_receipt(&db, &me);
            else if (choice == 7)
            {
                /* forget who was logged in */
                loggedIn = 0;
                memset(&me, 0, sizeof(me));
                printf("You are logged out.\n");
            }
            else if (choice == 0)
                running = 0;
            else
                printf("Please type one of the numbers in the menu.\n");
        }
    }

    db_disconnect(&db);
    printf("Goodbye\n");
    return 0;
}