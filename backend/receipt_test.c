#include <stdio.h>
#include <string.h>
#include "db.h"
#include "login.h"
#include "history.h"
#include "receipt.h"

/* finds the newest record of one type in a history list, gives 0 if there is none */
static int find_type(const HistoryItem *items, int count, const char *type)
{
    int i;

    for (i = 0; i < count; i++)
    {
        if (strcmp(items[i].type, type) == 0)
            return items[i].transactionId;
    }

    return 0;
}

/* prints a receipt like on paper */
static void print_receipt(const Receipt *r)
{
    printf("---------- RECEIPT ----------\n");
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

/* prints what happened in words */
static void show(int result, const Receipt *r)
{
    if (result == RECEIPT_OK)
        print_receipt(r);
    else if (result == RECEIPT_NOT_FOUND)
        printf("Receipt not found.\n");
    else
        printf("Something went wrong.\n");
}

int main(void)
{
    Database db;
    LoginInfo kofi;
    LoginInfo esi;
    HistoryItem items[HISTORY_MAX];
    Receipt r;
    int count;
    int transferId;
    int depositId;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* log in both people, that's how we get their user numbers */
    if (login_user(&db, "kofi.test@example.com", "Kofi@1234", &kofi) != LOGIN_OK ||
        login_user(&db, "esi.test@example.com", "Esi@1234", &esi) != LOGIN_OK)
    {
        printf("Login failed.\n");
        db_disconnect(&db);
        return 1;
    }

    /* use kofi's history to find real record numbers to test with */
    history_get(&db, kofi.userId, 50, items, &count);
    transferId = find_type(items, count, "Transfer");
    depositId = find_type(items, count, "Deposit");

    /* test 1: kofi looks at his transfer, he sent it so it says Out */
    printf("Test 1 (Kofi, his transfer):\n");
    show(receipt_get(&db, kofi.userId, transferId, &r), &r);

    /* test 2: esi looks at the same transfer, she got it so it says In */
    printf("\nTest 2 (Esi, the same transfer):\n");
    show(receipt_get(&db, esi.userId, transferId, &r), &r);

    /* test 3: esi tries to look at kofi's deposit, it's not hers so it must be blocked */
    printf("\nTest 3 (Esi, Kofi's deposit): ");
    show(receipt_get(&db, esi.userId, depositId, &r), &r);

    /* test 4: a record number that doesn't exist */
    printf("Test 4 (record 99999): ");
    show(receipt_get(&db, kofi.userId, 99999, &r), &r);

    /* test 5: a bad record number */
    printf("Test 5 (record -1): ");
    show(receipt_get(&db, kofi.userId, -1, &r), &r);

    db_disconnect(&db);
    return 0;
}