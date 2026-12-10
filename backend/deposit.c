#include <stdio.h>
#include <string.h>
#include "deposit.h"
#include "validate.h"

int deposit_money(Database *db, int userId, const char *amount, const char *description, DepositResult *result)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLLEN nts = SQL_NTS;
    SQLLEN nothing = SQL_NULL_DATA;
    SQLLEN len;
    SQLINTEGER id = userId;
    SQLINTEGER accountId = 0;
    SQLINTEGER transactionId = 0;
    char newBalance[32];

    /* check what we were given */
    if (!validate_amount(amount) || strlen(description) > 100)
        return DEPOSIT_BAD_INPUT;

    /* autosave off, so the money and the record are one package */
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);

    /* step 1: add the money, the database does the math in one command */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_amount(stmt, 1, amount, &nts);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"UPDATE Accounts SET Balance = Balance + ? "
                   "OUTPUT INSERTED.AccountID, INSERTED.Balance "
                   "WHERE UserID = ? AND Status = 'Active'",
        SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return DEPOSIT_ERROR;
    }

    ret = SQLFetch(stmt);

    /* no row came back, so there is no active account for this user */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return DEPOSIT_NO_ACCOUNT;
    }

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return DEPOSIT_ERROR;
    }

    /* take the account number and the new balance out of the answer */
    SQLGetData(stmt, 1, SQL_C_SLONG, &accountId, 0, &len);
    SQLGetData(stmt, 2, SQL_C_CHAR, newBalance, sizeof(newBalance), &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* step 2: write the record, like a receipt in a book */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &accountId, 0, NULL);
    bind_amount(stmt, 2, amount, &nts);
    bind_text(stmt, 3, description, description[0] == '\0' ? &nothing : &nts);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"INSERT INTO Transactions (AccountID, TransactionType, Amount, TransactionDate, Description, Status, RelatedAccountID) "
                   "OUTPUT INSERTED.TransactionID "
                   "VALUES (?, 'Deposit', ?, SYSDATETIME(), ?, 'Success', NULL)",
        SQL_NTS);

    if (!worked(ret) || !worked(SQLFetch(stmt)))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return DEPOSIT_ERROR;
    }

    /* get the number of the record we just wrote */
    SQLGetData(stmt, 1, SQL_C_SLONG, &transactionId, 0, &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* both worked, keep them */
    end_work(db, 1);

    result->transactionId = transactionId;
    strcpy(result->newBalance, newBalance);
    return DEPOSIT_OK;
}