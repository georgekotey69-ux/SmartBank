#include <stdio.h>
#include <string.h>
#include "transfer.h"
#include "validate.h"

/* checks if this user has an active account, we use it to say why a transfer failed */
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

int transfer_money(Database *db, int userId, const char *toAccountNumber, const char *amount,
                   const char *description, TransferResult *result)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLLEN nts = SQL_NTS;
    SQLLEN nothing = SQL_NULL_DATA;
    SQLLEN len;
    SQLINTEGER id = userId;
    SQLINTEGER senderAccountId = 0;
    SQLINTEGER receiverAccountId = 0;
    SQLINTEGER transactionId = 0;
    char senderNumber[11];
    char newBalance[32];

    /* check what we were given */
    if (!validate_amount(amount) || !validate_account_number(toAccountNumber) || strlen(description) > 100)
        return TRANSFER_BAD_INPUT;

    /* autosave off, so money out, money in and the record are one package */
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);

    /* step 1: take the money from the sender, only if the balance is big enough */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_amount(stmt, 1, amount, &nts);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);
    bind_amount(stmt, 3, amount, &nts);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"UPDATE Accounts SET Balance = Balance - ? "
                   "OUTPUT INSERTED.AccountID, INSERTED.Balance, INSERTED.AccountNumber "
                   "WHERE UserID = ? AND Status = 'Active' AND Balance >= ?",
        SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_ERROR;
    }

    ret = SQLFetch(stmt);

    /* no row came back, so either there's no active account or not enough money */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);

        if (has_active_account(db, userId))
            return TRANSFER_NOT_ENOUGH;

        return TRANSFER_NO_ACCOUNT;
    }

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_ERROR;
    }

    /* take the sender's account id, new balance and account number out of the answer */
    SQLGetData(stmt, 1, SQL_C_SLONG, &senderAccountId, 0, &len);
    SQLGetData(stmt, 2, SQL_C_CHAR, newBalance, sizeof(newBalance), &len);
    SQLGetData(stmt, 3, SQL_C_CHAR, senderNumber, sizeof(senderNumber), &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* nobody can send money to their own account, undo the money we took */
    if (strcmp(senderNumber, toAccountNumber) == 0)
    {
        end_work(db, 0);
        return TRANSFER_SAME_ACCOUNT;
    }

    /* step 2: give the money to the receiver, their account must be active */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_amount(stmt, 1, amount, &nts);
    bind_text(stmt, 2, toAccountNumber, &nts);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"UPDATE Accounts SET Balance = Balance + ? "
                   "OUTPUT INSERTED.AccountID "
                   "WHERE AccountNumber = ? AND Status = 'Active'",
        SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_ERROR;
    }

    ret = SQLFetch(stmt);

    /* no row came back, so the receiver doesn't exist or isn't active, undo the money we took */
    if (ret == SQL_NO_DATA)
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_NO_RECEIVER;
    }

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_ERROR;
    }

    SQLGetData(stmt, 1, SQL_C_SLONG, &receiverAccountId, 0, &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* step 3: write one record, from the sender to the receiver, like one cheque */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &senderAccountId, 0, NULL);
    bind_amount(stmt, 2, amount, &nts);
    bind_text(stmt, 3, description, description[0] == '\0' ? &nothing : &nts);
    SQLBindParameter(stmt, 4, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &receiverAccountId, 0, NULL);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"INSERT INTO Transactions (AccountID, TransactionType, Amount, TransactionDate, Description, Status, RelatedAccountID) "
                   "OUTPUT INSERTED.TransactionID "
                   "VALUES (?, 'Transfer', ?, SYSDATETIME(), ?, 'Success', ?)",
        SQL_NTS);

    if (!worked(ret) || !worked(SQLFetch(stmt)))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return TRANSFER_ERROR;
    }

    /* get the number of the record we just wrote */
    SQLGetData(stmt, 1, SQL_C_SLONG, &transactionId, 0, &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* all three worked, keep them */
    end_work(db, 1);

    result->transactionId = transactionId;
    strcpy(result->newBalance, newBalance);
    return TRANSFER_OK;
}