#include <stdio.h>
#include <string.h>
#include "withdraw.h"
#include "validate.h"

/* checks if this user has an active account, we use it to say why a withdraw failed */
static int has_active_account(Database *db, int userId)
{
    SQLHSTMT stmt;
    SQLINTEGER id = userId;
    SQLINTEGER count = 0;
    SQLLEN len;
    int found = 0;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    if (worked(SQLExecDirect(stmt,
            (SQLCHAR *)"SELECT COUNT(*) FROM Accounts WHERE UserID = ? AND Status = 'Active'",
            SQL_NTS)) && worked(SQLFetch(stmt)))
    {
        SQLGetData(stmt, 1, SQL_C_SLONG, &count, 0, &len);
        found = count > 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return found;
}

int withdraw_money(Database *db, int userId, const char *amount, const char *description, WithdrawResult *result)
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
        return WITHDRAW_BAD_INPUT;

    /* autosave off, so the money and the record are one package */
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);

    /* step 1: take the money out, but only if the balance is big enough */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_amount(stmt, 1, amount, &nts);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);
    bind_amount(stmt, 3, amount, &nts);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"UPDATE Accounts SET Balance = Balance - ? "
                   "OUTPUT INSERTED.AccountID, INSERTED.Balance "
                   "WHERE UserID = ? AND Status = 'Active' AND Balance >= ?",
        SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return WITHDRAW_ERROR;
    }

    ret = SQLFetch(stmt);

    /* no row came back, so either there's no active account or not enough money */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);

        if (has_active_account(db, userId))
            return WITHDRAW_NOT_ENOUGH;

        return WITHDRAW_NO_ACCOUNT;
    }

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return WITHDRAW_ERROR;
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
                   "VALUES (?, 'Withdrawal', ?, SYSDATETIME(), ?, 'Success', NULL)",
        SQL_NTS);

    if (!worked(ret) || !worked(SQLFetch(stmt)))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return WITHDRAW_ERROR;
    }

    /* get the number of the record we just wrote */
    SQLGetData(stmt, 1, SQL_C_SLONG, &transactionId, 0, &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* both worked, keep them */
    end_work(db, 1);

    result->transactionId = transactionId;
    strcpy(result->newBalance, newBalance);
    return WITHDRAW_OK;
}