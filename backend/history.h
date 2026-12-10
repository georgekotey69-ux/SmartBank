#ifndef HISTORY_H
#define HISTORY_H

#include "db.h"

/* the answers history_get can give back */
#define HISTORY_OK 0
#define HISTORY_BAD_INPUT 1
#define HISTORY_ERROR 2

/* the most records we give in one go */
#define HISTORY_MAX 100

/* one line of the history page */
typedef struct
{
    int transactionId;
    char type[20];
    char direction[4];
    char amount[32];
    char date[20];
    char description[101];
    char status[20];
    char otherAccount[11];
} HistoryItem;

/* gets the newest records for one logged in user, count says how many we found */
int history_get(Database *db, int userId, int limit, HistoryItem *items, int *count);

#endif