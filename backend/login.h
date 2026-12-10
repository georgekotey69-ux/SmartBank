#ifndef LOGIN_H
#define LOGIN_H

#include "db.h"

/* the answers the login functions can give back */
#define LOGIN_OK 0
#define LOGIN_WRONG 1
#define LOGIN_INACTIVE 2
#define LOGIN_ERROR 3
#define LOGIN_LOCKED 4

/* who is logged in, we fill this if the login works */
typedef struct
{
    int userId;
    char accountNumber[11];
} LoginInfo;

/* checks the email and password, the old way, our test files still use it, it has no lock */
int login_user(Database *db, const char *email, const char *password, LoginInfo *info);

/* checks the account number and password, this is what the website uses, 5 wrong tries lock it for 15 minutes */
int login_by_account(Database *db, const char *accountNumber, const char *password, LoginInfo *info);

#endif