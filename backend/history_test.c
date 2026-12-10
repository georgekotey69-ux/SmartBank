#include <stdio.h>
#include "db.h"
#include "login.h"
#include "history.h"

/* prints the history as lines */
static void print_history(const HistoryItem *items, int count)
{
    int i;

    if (count == 0)
        printf("No records yet.\n");

    for (i = 0; i < count; i++)
    {
        printf("%-3d %-10s %-3s %9s  %s  %-10s  %s\n",
               items[i].transactionId, items[i].type, items[i].direction,
               items[i].amount, items[i].date, items[i].otherAccount,
               items[i].description);
    }
}

int main(void)
{
    Database db;
    LoginInfo kofi;
    LoginInfo esi;
    HistoryItem items[HISTORY_MAX];
    int count;
    int result;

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

    /* test 1: kofi's history, newest first */
    printf("Kofi's history:\n");
    result = history_get(&db, kofi.userId, 10, items, &count);

    if (result == HISTORY_OK)
        print_history(items, count);
    else
        printf("Something went wrong.\n");

    /* test 2: esi's history, she should see the money she got from kofi */
    printf("\nEsi's history:\n");
    result = history_get(&db, esi.userId, 10, items, &count);

    if (result == HISTORY_OK)
        print_history(items, count);
    else
        printf("Something went wrong.\n");

    /* test 3: ask for only 2 records */
    printf("\nKofi's last 2:\n");
    result = history_get(&db, kofi.userId, 2, items, &count);

    if (result == HISTORY_OK)
        print_history(items, count);

    /* test 4: a bad number of records, should be blocked */
    result = history_get(&db, kofi.userId, 0, items, &count);
    printf("\nTest 4 (0 records): ");

    if (result == HISTORY_BAD_INPUT)
        printf("That number is not valid.\n");
    else
        printf("Something else happened.\n");

    /* test 5: a user that doesn't exist, should give an empty list */
    result = history_get(&db, 99999, 10, items, &count);
    printf("Test 5 (user 99999): ");

    if (result == HISTORY_OK && count == 0)
        printf("No records.\n");
    else
        printf("Something else happened.\n");

    db_disconnect(&db);
    return 0;
}