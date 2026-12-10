#include <stdio.h>
#include "db.h"
#include "login.h"
#include "account.h"
#include "withdraw.h"

/* prints what happened in words */
static void show(int result, const WithdrawResult *r)
{
    if (result == WITHDRAW_OK)
        printf("Withdrawn. New balance: %s, transaction %d\n", r->newBalance, r->transactionId);
    else if (result == WITHDRAW_BAD_INPUT)
        printf("That amount is not valid.\n");
    else if (result == WITHDRAW_NO_ACCOUNT)
        printf("No active account found.\n");
    else if (result == WITHDRAW_NOT_ENOUGH)
        printf("Not enough money.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo info;
    AccountInfo account;
    WithdrawResult r;
    int result;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* log in first, that's how we get the user number */
    result = login_user(&db, "kofi.test@example.com", "Kofi@1234", &info);

    if (result != LOGIN_OK)
    {
        printf("Login failed.\n");
        db_disconnect(&db);
        return 1;
    }

    /* test 1: a normal withdrawal */
    printf("Test 1 (100.00): ");
    show(withdraw_money(&db, info.userId, "100.00", "Cash withdrawal", &r), &r);

    /* test 2: small amount, and no description is fine */
    printf("Test 2 (0.50): ");
    show(withdraw_money(&db, info.userId, "0.50", "", &r), &r);

    /* test 3: more than he has, should be blocked */
    printf("Test 3 (1000000.00): ");
    show(withdraw_money(&db, info.userId, "1000000.00", "", &r), &r);

    /* tests 4 to 7: bad amounts, all should be blocked */
    printf("Test 4 (-20): ");
    show(withdraw_money(&db, info.userId, "-20", "", &r), &r);

    printf("Test 5 (0): ");
    show(withdraw_money(&db, info.userId, "0", "", &r), &r);

    printf("Test 6 (abc): ");
    show(withdraw_money(&db, info.userId, "abc", "", &r), &r);

    printf("Test 7 (10.999): ");
    show(withdraw_money(&db, info.userId, "10.999", "", &r), &r);

    /* test 8: a user that doesn't exist */
    printf("Test 8 (user 99999): ");
    show(withdraw_money(&db, 99999, "10.00", "", &r), &r);

    /* look at the balance at the end, the blocked ones must not have changed it */
    if (account_get(&db, info.userId, &account) == ACCOUNT_OK)
        printf("Balance at the end: %s\n", account.balance);

    db_disconnect(&db);
    return 0;
}