#include <stdio.h>
#include <string.h>
#include "account.h"

int account_get(Database *db, int userId, AccountInfo *info)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER id = userId;
    SQLLEN len;

    /* make a question slip and put the user number in the ? */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    /* ask for this one person's name and account (JOIN) */
    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"SELECT u.FirstName, u.LastName, a.AccountNumber, a.Balance, a.Status "
                   "FROM Users u JOIN Accounts a ON a.UserID = u.UserId "
                   "WHERE u.UserId = ?",
        SQL_NTS);

    if (!worked(ret))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return ACCOUNT_ERROR;
    }

    /* move to the answer row */
    ret = SQLFetch(stmt);

    /* nobody has this user number */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return ACCOUNT_NOT_FOUND;
    }

    if (!worked(ret))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return ACCOUNT_ERROR;
    }

    /* take everything out of the answer, balance comes as text so it's never rounded wrong */
    SQLGetData(stmt, 1, SQL_C_CHAR, info->firstName, sizeof(info->firstName), &len);
    SQLGetData(stmt, 2, SQL_C_CHAR, info->lastName, sizeof(info->lastName), &len);
    SQLGetData(stmt, 3, SQL_C_CHAR, info->accountNumber, sizeof(info->accountNumber), &len);
    SQLGetData(stmt, 4, SQL_C_CHAR, info->balance, sizeof(info->balance), &len);
    SQLGetData(stmt, 5, SQL_C_CHAR, info->status, sizeof(info->status), &len);

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return ACCOUNT_OK;
}
int account_find_payee(Database *db, const char *accountNumber, char *name, int size)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLLEN nts = SQL_NTS;
    char first[64];
    char last[64];
    int result = -1;

    name[0] = '\0';

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, accountNumber, &nts);

    /* only active people with active accounts can be paid */
    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"SELECT u.FirstName, u.LastName FROM Accounts a JOIN Users u ON u.UserId = a.UserID "
                   "WHERE a.AccountNumber = ? AND a.Status = 'Active' AND u.Status = 'Active'",
        SQL_NTS);

    if (worked(ret))
    {
        ret = SQLFetch(stmt);

        if (ret == SQL_NO_DATA)
        {
            result = 0;
        }
        else if (worked(ret))
        {
            get_text(stmt, 1, first, sizeof(first));
            get_text(stmt, 2, last, sizeof(last));

            /* only the first name and the first letter of the last name, so a stranger can't learn full names */
            if (last[0] != '\0')
                snprintf(name, size, "%s %c.", first, last[0]);
            else
                snprintf(name, size, "%s", first);

            result = 1;
        }
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return result;
}