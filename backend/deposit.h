#ifndef DEPOSIT_H
#define DEPOSIT_H

#include "db.h"

/* the answers deposit_money can give back */
#define DEPOSIT_OK 0
#define DEPOSIT_BAD_INPUT 1
#define DEPOSIT_NO_ACCOUNT 2
#define DEPOSIT_ERROR 3

/* what we hand back after a deposit, the receipt page will need these */
typedef struct
{
    int transactionId;
    char newBalance[32];
} DepositResult;

/* puts money into the account of the logged in user */
int deposit_money(Database *db, int userId, const char *amount, const char *description, DepositResult *result);

#endif