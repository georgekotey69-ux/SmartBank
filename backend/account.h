#ifndef ACCOUNT_H
#define ACCOUNT_H

#include "db.h"

/* the answers account_get can give back */
#define ACCOUNT_OK 0
#define ACCOUNT_NOT_FOUND 1
#define ACCOUNT_ERROR 2

/* everything the dashboard needs to show */
typedef struct
{
    char firstName[50];
    char lastName[50];
    char accountNumber[11];
    char balance[32];
    char status[20];
} AccountInfo;

/* gets the name, account number and balance for one logged in user */
int account_get(Database *db, int userId, AccountInfo *info);
/* finds an active account by its number, gives 1 and a short name like Kofi M. if it exists, 0 if not, -1 if the database failed */
int account_find_payee(Database *db, const char *accountNumber, char *name, int size);

#endif