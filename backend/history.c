#include <stdio.h>
#include <string.h>
#include "history.h"

int history_get(Database *db, int userId, int limit, HistoryItem *items, int *count)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER lim = limit;
    SQLINTEGER id = userId;
    SQLINTEGER transactionId = 0;
    SQLLEN len;
    int n = 0;

    *count = 0;

    /* check how many they want */
    if (limit < 1 || limit > HISTORY_MAX)
        return HISTORY_BAD_INPUT;

    /* make a question slip, the first ? is how many, the second ? is who */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &lim, 0, NULL);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    /* get every record where this person's account is the sender or the receiver */
    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"SELECT TOP (?) t.TransactionID, t.TransactionType, "
                   "CASE WHEN t.TransactionType = 'Deposit' THEN 'In' "
                   "WHEN t.TransactionType = 'Withdrawal' THEN 'Out' "
                   "WHEN t.AccountID = a.AccountID THEN 'Out' ELSE 'In' END, "
                   "t.Amount, CONVERT(varchar(19), t.TransactionDate, 120), "
                   "t.Description, t.Status, o.AccountNumber "
                   "FROM Accounts a "
                   "JOIN Transactions t ON t.AccountID = a.AccountID OR t.RelatedAccountID = a.AccountID "
                   "LEFT JOIN Accounts o ON o.AccountID = "
                   "CASE WHEN t.AccountID = a.AccountID THEN t.RelatedAccountID ELSE t.AccountID END "
                   "WHERE a.UserID = ? "
                   "ORDER BY t.TransactionDate DESC, t.TransactionID DESC",
        SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return HISTORY_ERROR;
    }

    /* read the rows one by one */
    while (n < limit)
    {
        ret = SQLFetch(stmt);

        /* no more rows */
        if (ret == SQL_NO_DATA)
            break;

        if (!worked(ret))
        {
            show_error(stmt);
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return HISTORY_ERROR;
        }

        /* take each thing out of the row and put it in the next box */
        SQLGetData(stmt, 1, SQL_C_SLONG, &transactionId, 0, &len);
        items[n].transactionId = transactionId;

        get_text(stmt, 2, items[n].type, sizeof(items[n].type));
        get_text(stmt, 3, items[n].direction, sizeof(items[n].direction));
        get_text(stmt, 4, items[n].amount, sizeof(items[n].amount));
        get_text(stmt, 5, items[n].date, sizeof(items[n].date));
        get_text(stmt, 6, items[n].description, sizeof(items[n].description));
        get_text(stmt, 7, items[n].status, sizeof(items[n].status));
        get_text(stmt, 8, items[n].otherAccount, sizeof(items[n].otherAccount));

        n++;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    *count = n;
    return HISTORY_OK;
}