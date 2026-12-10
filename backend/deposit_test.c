#include <stdio.h>
#include "db.h"
#include "login.h"
#include "deposit.h"

/* prints what happened in words */
static void show(int result, const DepositResult *r)
{
    if (result == DEPOSIT_OK)
        printf("Deposited. New balance: %s, transaction %d\n", r->newBalance, r->transactionId);
    else if (result == DEPOSIT_BAD_INPUT)
        printf("That amount is not valid.\n");
    else if (result == DEPOSIT_NO_ACCOUNT)
        printf("No active account found.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo info;
    DepositResult r;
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

    /* test 1: a normal deposit */
    printf("Test 1 (500.00): ");
    show(deposit_money(&db, info.userId, "500.00", "Cash deposit", &r), &r);

    /* test 2: one decimal is fine, and no description is fine */
    printf("Test 2 (49.5): ");
    show(deposit_money(&db, info.userId, "49.5", "", &r), &r);

    /* tests 3 to 6: bad amounts, all should be blocked */
    printf("Test 3 (-20): ");
    show(deposit_money(&db, info.userId, "-20", "", &r), &r);

    printf("Test 4 (0): ");
    show(deposit_money(&db, info.userId, "0", "", &r), &r);

    printf("Test 5 (abc): ");
    show(deposit_money(&db, info.userId, "abc", "", &r), &r);

    printf("Test 6 (10.999): ");
    show(deposit_money(&db, info.userId, "10.999", "", &r), &r);

    /* test 7: a user that doesn't exist */
    printf("Test 7 (user 99999): ");
    show(deposit_money(&db, 99999, "10.00", "", &r), &r);

    db_disconnect(&db);
    return 0;
}