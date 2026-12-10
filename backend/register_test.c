#include <stdio.h>
#include "db.h"
#include "register.h"

/* prints what happened in words */
static void show(int result, const char *accountNumber)
{
    if (result == REGISTER_OK)
        printf("Registered. Account number: %s\n", accountNumber);
    else if (result == REGISTER_BAD_INPUT)
        printf("Some details are not valid.\n");
    else if (result == REGISTER_EMAIL_TAKEN)
        printf("That email is already used.\n");
    else if (result == REGISTER_UNDERAGE)
        printf("You must be 18 or older.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    char accountNumber[11];
    int result;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* test 1: a young person, should be blocked */
    result = register_user(&db, "Kwesi", "", "Boateng", "2015-06-01", "kwesi.test@example.com", "Kwesi@1234", accountNumber);
    printf("Test 1 (young person): ");
    show(result, accountNumber);

    /* test 2: an adult, should work */
    result = register_user(&db, "Kofi", "", "Mensah", "1998-05-20", "kofi.test@example.com", "Kofi@1234", accountNumber);
    printf("Test 2 (adult): ");
    show(result, accountNumber);

    db_disconnect(&db);
    return 0;
}