#include <stdio.h>
#include <string.h>
#include "login.h"
#include "hash.h"
#include "validate.h"
#include "lockout.h"

/* a made up saved password, used when nobody is found, so a wrong account takes as long as a wrong password */
#define DUMMY_HASH "00000000" "00000000" "00000000" "00000000" ":" \
                   "00000000" "00000000" "00000000" "00000000" \
                   "00000000" "00000000" "00000000" "00000000"

/* find the person by email */
static const char *SQL_BY_EMAIL =
    "SELECT u.UserId, u.PasswordHash, u.Status, a.Status, a.AccountNumber "
    "FROM Users u JOIN Accounts a ON a.UserID = u.UserId "
    "WHERE u.Email = ?";

/* find the person by account number */
static const char *SQL_BY_ACCOUNT =
    "SELECT u.UserId, u.PasswordHash, u.Status, a.Status, a.AccountNumber "
    "FROM Accounts a JOIN Users u ON u.UserId = a.UserID "
    "WHERE a.AccountNumber = ?";

/* does the real work for both ways of logging in, only the question is different */
static int run_login(Database *db, const char *sql, const char *value, const char *password, LoginInfo *info)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLLEN nts = SQL_NTS;
    SQLLEN len;
    SQLINTEGER userId = 0;
    char hash[HASH_SIZE];
    char userStatus[20];
    char accountStatus[20];
    char accountNumber[11];

    /* make a question slip and put the email or account number in the ? */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, value, &nts);

    ret = SQLExecDirect(stmt, (SQLCHAR *)sql, SQL_NTS);

    if (!worked(ret))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return LOGIN_ERROR;
    }

    ret = SQLFetch(stmt);

    /* nobody found, we still do the same work as a real login so it takes the same time */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        hash_verify(password, DUMMY_HASH);
        return LOGIN_WRONG;
    }

    if (!worked(ret))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return LOGIN_ERROR;
    }

    /* take the things we need out of the answer */
    SQLGetData(stmt, 1, SQL_C_SLONG, &userId, 0, &len);
    SQLGetData(stmt, 2, SQL_C_CHAR, hash, sizeof(hash), &len);
    SQLGetData(stmt, 3, SQL_C_CHAR, userStatus, sizeof(userStatus), &len);
    SQLGetData(stmt, 4, SQL_C_CHAR, accountStatus, sizeof(accountStatus), &len);
    SQLGetData(stmt, 5, SQL_C_CHAR, accountNumber, sizeof(accountNumber), &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* check the password first, so we don't leak the status to a stranger */
    if (!hash_verify(password, hash))
        return LOGIN_WRONG;

    /* the person and the account must both be active */
    if (strcmp(userStatus, "Active") != 0 || strcmp(accountStatus, "Active") != 0)
        return LOGIN_INACTIVE;

    /* login worked, hand back who it is */
    info->userId = userId;
    strcpy(info->accountNumber, accountNumber);
    return LOGIN_OK;
}

int login_user(Database *db, const char *email, const char *password, LoginInfo *info)
{
    return run_login(db, SQL_BY_EMAIL, email, password, info);
}

int login_by_account(Database *db, const char *accountNumber, const char *password, LoginInfo *info)
{
    int locked;
    int result;

    /* an account number is exactly 10 digits, anything else can't be right */
    if (!validate_account_number(accountNumber))
    {
        hash_verify(password, DUMMY_HASH);
        return LOGIN_WRONG;
    }

    /* locked means we don't even look at the password, so a right guess during the lock still fails */
    locked = lockout_is_locked(db, accountNumber);

    if (locked < 0)
        return LOGIN_ERROR;

    if (locked)
        return LOGIN_LOCKED;

    result = run_login(db, SQL_BY_ACCOUNT, accountNumber, password, info);

    /* write down every wrong try, even for accounts that don't exist, so nobody can tell which are real */
    if (result == LOGIN_WRONG)
        lockout_fail(db, accountNumber);
    else if (result == LOGIN_OK)
        lockout_clear(db, accountNumber);

    return result;
}