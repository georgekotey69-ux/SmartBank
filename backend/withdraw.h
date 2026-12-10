#ifndef WITHDRAW_H
#define WITHDRAW_H

#include "db.h"

/* the answers withdraw_money can give back */
#define WITHDRAW_OK 0
#define WITHDRAW_BAD_INPUT 1
#define WITHDRAW_NO_ACCOUNT 2
#define WITHDRAW_NOT_ENOUGH 3
#define WITHDRAW_ERROR 4

/* what we hand back after a withdrawal, the receipt page will need these */
typedef struct
{
    int transactionId;
    char newBalance[32];
} WithdrawResult;

/* takes money out of the account of the logged in user */
int withdraw_money(Database *db, int userId, const char *amount, const char *description, WithdrawResult *result);

#endif