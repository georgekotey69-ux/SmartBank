#include <stdio.h>
#include "db.h"
#include "login.h"

/* prints what happened in words */
static void show(int result, const LoginInfo *info)
{
    if (result == LOGIN_OK)
        printf("Logged in. User %d, account %s\n", info->userId, info->accountNumber);
    else if (result == LOGIN_WRONG)
        printf("Wrong email or password.\n");
    else if (result == LOGIN_INACTIVE)
        printf("This account is not active.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo info;
    int result;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* test 1: right password, should work */
    result = login_user(&db, "kofi.test@example.com", "Kofi@1234", &info);
    printf("Test 1 (right password): ");
    show(result, &info);

    /* test 2: wrong password, should be blocked */
    result = login_user(&db, "kofi.test@example.com", "Kofi@9999", &info);
    printf("Test 2 (wrong password): ");
    show(result, &info);

    /* test 3: email that isn't in the database, same answer as test 2 */
    result = login_user(&db, "nobody@example.com", "Kofi@1234", &info);
    printf("Test 3 (unknown email): ");
    show(result, &info);

    db_disconnect(&db);
    return 0;
}