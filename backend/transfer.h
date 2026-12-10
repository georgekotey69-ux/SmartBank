#ifndef TRANSFER_H
#define TRANSFER_H

#include "db.h"

/* the answers transfer_money can give back */
#define TRANSFER_OK 0
#define TRANSFER_BAD_INPUT 1
#define TRANSFER_NO_ACCOUNT 2
#define TRANSFER_NOT_ENOUGH 3
#define TRANSFER_NO_RECEIVER 4
#define TRANSFER_SAME_ACCOUNT 5
#define TRANSFER_ERROR 6

/* what we hand back after a transfer, the receipt page will need these */
typedef struct
{
    int transactionId;
    char newBalance[32];
} TransferResult;

/* sends money from the logged in user to another account number */
int transfer_money(Database *db, int userId, const char *toAccountNumber, const char *amount,
                   const char *description, TransferResult *result);

#endif