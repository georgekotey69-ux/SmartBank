#include <stdio.h>
#include "db.h"
#include "register.h"
#include "login.h"
#include "account.h"
#include "transfer.h"

/* prints what happened in words */
static void show(int result, const TransferResult *r)
{
    if (result == TRANSFER_OK)
        printf("Sent. Sender's new balance: %s, transaction %d\n", r->newBalance, r->transactionId);
    else if (result == TRANSFER_BAD_INPUT)
        printf("That account number or amount is not valid.\n");
    else if (result == TRANSFER_NO_ACCOUNT)
        printf("No active account found.\n");
    else if (result == TRANSFER_NOT_ENOUGH)
        printf("Not enough money.\n");
    else if (result == TRANSFER_NO_RECEIVER)
        printf("Receiver account not found.\n");
    else if (result == TRANSFER_SAME_ACCOUNT)
        printf("You can't send money to your own account.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo kofi;
    LoginInfo esi;
    AccountInfo kofiAccount;
    AccountInfo esiAccount;
    TransferResult r;
    char newNumber[11];

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* make a second test person to send money to, it's fine if she already exists */
    register_user(&db, "Esi", "", "Quaye", "1999-01-15", "esi.test@example.com", "Esi@1234", newNumber);

    /* log in both people, login gives us their user number and account number */
    if (login_user(&db, "kofi.test@example.com", "Kofi@1234", &kofi) != LOGIN_OK ||
        login_user(&db, "esi.test@example.com", "Esi@1234", &esi) != LOGIN_OK)
    {
        printf("Login failed.\n");
        db_disconnect(&db);
        return 1;
    }

    /* test 1: kofi sends 50.00 to esi, should work */
    printf("Test 1 (50.00 to Esi): ");
    show(transfer_money(&db, kofi.userId, esi.accountNumber, "50.00", "Lunch money", &r), &r);

    /* test 2: more than he has, should be blocked */
    printf("Test 2 (1000000.00): ");
    show(transfer_money(&db, kofi.userId, esi.accountNumber, "1000000.00", "", &r), &r);

    /* test 3: kofi sends to his own account, should be blocked */
    printf("Test 3 (own account): ");
    show(transfer_money(&db, kofi.userId, kofi.accountNumber, "10.00", "", &r), &r);

    /* test 4: an account number that doesn't exist (0000000000 can never be real) */
    printf("Test 4 (account that doesn't exist): ");
    show(transfer_money(&db, kofi.userId, "0000000000", "10.00", "", &r), &r);

    /* test 5: a bad account number */
    printf("Test 5 (bad account number): ");
    show(transfer_money(&db, kofi.userId, "abc", "10.00", "", &r), &r);

    /* test 6: a bad amount */
    printf("Test 6 (-5): ");
    show(transfer_money(&db, kofi.userId, esi.accountNumber, "-5", "", &r), &r);

    /* look at both balances at the end, the blocked ones must not have changed anything */
    if (account_get(&db, kofi.userId, &kofiAccount) == ACCOUNT_OK)
        printf("Kofi's balance at the end: %s\n", kofiAccount.balance);

    if (account_get(&db, esi.userId, &esiAccount) == ACCOUNT_OK)
        printf("Esi's balance at the end: %s\n", esiAccount.balance);

    db_disconnect(&db);
    return 0;
}