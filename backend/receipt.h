#ifndef RECEIPT_H
#define RECEIPT_H

#include "db.h"

/* the answers receipt_get can give back */
#define RECEIPT_OK 0
#define RECEIPT_NOT_FOUND 1
#define RECEIPT_ERROR 2

/* everything the receipt page shows */
typedef struct
{
    int transactionId;
    char type[20];
    char direction[4];
    char amount[32];
    char date[20];
    char description[101];
    char status[20];
    char myAccount[11];
    char otherAccount[11];
    char myName[110];
    char otherName[110];
} Receipt;

/* gets one record, but only if it belongs to this logged in user.
   myName is the full name, otherName is short like Kofi M. */
int receipt_get(Database *db, int userId, int transactionId, Receipt *receipt);

#endif