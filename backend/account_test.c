#include <stdio.h>
#include "db.h"
#include "login.h"
#include "account.h"

int main(void)
{
    Database db;
    LoginInfo info;
    AccountInfo account;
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

    /* test 1: use the user number from the login, never one typed by the person */
    result = account_get(&db, info.userId, &account);

    if (result == ACCOUNT_OK)
    {
        printf("Name: %s %s\n", account.firstName, account.lastName);
        printf("Account: %s\n", account.accountNumber);
        printf("Balance: %s\n", account.balance);
        printf("Status: %s\n", account.status);
    }
    else
        printf("Something went wrong.\n");

    /* test 2: a user number that doesn't exist */
    result = account_get(&db, 99999, &account);
    printf("Test 2 (user that doesn't exist): ");

    if (result == ACCOUNT_NOT_FOUND)
        printf("No account found.\n");
    else
        printf("Something else happened.\n");

    db_disconnect(&db);
    return 0;
}