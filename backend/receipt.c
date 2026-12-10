#include <stdio.h>
#include <string.h>
#include "receipt.h"

/* finds this record, but only if this person's account is the sender or the receiver */
static const char *SQL_RECEIPT =
    "SELECT t.TransactionID, t.TransactionType, "
    "CASE WHEN t.TransactionType = 'Deposit' THEN 'In' "
    "WHEN t.TransactionType = 'Withdrawal' THEN 'Out' "
    "WHEN t.AccountID = a.AccountID THEN 'Out' ELSE 'In' END, "
    "t.Amount, "
    "CONVERT(varchar(11), t.TransactionDate, 106) + ', ' + CONVERT(varchar(5), t.TransactionDate, 108), "
    "t.Description, t.Status, a.AccountNumber, o.AccountNumber, "
    "u.FirstName, u.LastName, ou.FirstName, ou.LastName "
    "FROM Accounts a "
    "JOIN Users u ON u.UserId = a.UserID "
    "JOIN Transactions t ON t.AccountID = a.AccountID OR t.RelatedAccountID = a.AccountID "
    "LEFT JOIN Accounts o ON o.AccountID = "
    "CASE WHEN t.AccountID = a.AccountID THEN t.RelatedAccountID ELSE t.AccountID END "
    "LEFT JOIN Users ou ON ou.UserId = o.UserID "
    "WHERE a.UserID = ? AND t.TransactionID = ?";

int receipt_get(Database *db, int userId, int transactionId, Receipt *receipt)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER id = userId;
    SQLINTEGER tid = transactionId;
    SQLINTEGER number = 0;
    SQLLEN len;
    char myFirst[64];
    char myLast[64];
    char otherFirst[64];
    char otherLast[64];

    /* a record number is always 1 or more */
    if (transactionId < 1)
        return RECEIPT_NOT_FOUND;

    /* make a question slip, the first ? is who, the second ? is which record */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &tid, 0, NULL);

    ret = SQLExecDirect(stmt, (SQLCHAR *)SQL_RECEIPT, SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return RECEIPT_ERROR;
    }

    ret = SQLFetch(stmt);

    /* nothing came back, it either doesn't exist or isn't theirs, we say the same thing for both */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return RECEIPT_NOT_FOUND;
    }

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return RECEIPT_ERROR;
    }

    /* take each thing out of the row and put it in the box */
    SQLGetData(stmt, 1, SQL_C_SLONG, &number, 0, &len);
    receipt->transactionId = number;

    get_text(stmt, 2, receipt->type, sizeof(receipt->type));
    get_text(stmt, 3, receipt->direction, sizeof(receipt->direction));
    get_text(stmt, 4, receipt->amount, sizeof(receipt->amount));
    get_text(stmt, 5, receipt->date, sizeof(receipt->date));
    get_text(stmt, 6, receipt->description, sizeof(receipt->description));
    get_text(stmt, 7, receipt->status, sizeof(receipt->status));
    get_text(stmt, 8, receipt->myAccount, sizeof(receipt->myAccount));
    get_text(stmt, 9, receipt->otherAccount, sizeof(receipt->otherAccount));
    get_text(stmt, 10, myFirst, sizeof(myFirst));
    get_text(stmt, 11, myLast, sizeof(myLast));
    get_text(stmt, 12, otherFirst, sizeof(otherFirst));
    get_text(stmt, 13, otherLast, sizeof(otherLast));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* my own name shows in full */
    snprintf(receipt->myName, sizeof(receipt->myName), "%s %s", myFirst, myLast);

    /* the other person only shows as the first name and the first letter of the last name */
    if (otherFirst[0] == '\0')
        receipt->otherName[0] = '\0';
    else if (otherLast[0] != '\0')
        snprintf(receipt->otherName, sizeof(receipt->otherName), "%s %c.", otherFirst, otherLast[0]);
    else
        snprintf(receipt->otherName, sizeof(receipt->otherName), "%s", otherFirst);

    return RECEIPT_OK;
}