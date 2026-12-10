#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "historyview.h"
#include "money.h"

/* finds the newest 100 records and works out the balance after each one:
   balance after = today's balance minus everything that happened after that record */
static const char *SQL_HISTORY =
    "WITH moves AS ("
    " SELECT t.TransactionID, t.TransactionType, t.Amount, t.TransactionDate,"
    " CASE WHEN t.TransactionType = 'Deposit' THEN 1"
    " WHEN t.TransactionType = 'Withdrawal' THEN -1"
    " WHEN t.AccountID = a.AccountID THEN -1 ELSE 1 END AS Way,"
    " a.Balance AS Balance"
    " FROM Accounts a"
    " JOIN Transactions t ON t.AccountID = a.AccountID OR t.RelatedAccountID = a.AccountID"
    " WHERE a.UserID = ? AND t.Status = 'Success'"
    "), counted AS ("
    " SELECT TransactionID, TransactionType, Amount, TransactionDate, Way,"
    " Balance - ISNULL(SUM(Way * Amount) OVER (ORDER BY TransactionDate DESC, TransactionID DESC"
    " ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING), 0) AS BalanceAfter"
    " FROM moves"
    ") "
    "SELECT TOP (100) TransactionID, TransactionType, Way, CONVERT(varchar(32), Amount),"
    " CONVERT(varchar(11), TransactionDate, 106), CONVERT(varchar(32), BalanceAfter)"
    " FROM counted ORDER BY TransactionDate DESC, TransactionID DESC";

/* says yes if the text has only letters, numbers, spaces and . , - so it can never become code */
static int plain(const char *text)
{
    for (; *text != '\0'; text++)
    {
        if (!isalnum((unsigned char)*text) && *text != ' ' && *text != '.' && *text != ',' && *text != '-')
            return 0;
    }

    return 1;
}

/* adds one table row to the page text, gives 0 if there is no room left */
static int add_row(char *html, int size, int *n, int id, const char *type, int way,
                   const char *amount, const char *date, const char *balanceAfter)
{
    char money1[40];
    char money2[40];
    char row[600];
    const char *label = "Transfer";
    const char *kind = "transfer";
    int length;

    /* the words come from us, never from the database, so nothing strange can get in */
    if (strcmp(type, "Deposit") == 0)
    {
        label = "Deposit";
        kind = "deposit";
    }
    else if (strcmp(type, "Withdrawal") == 0)
    {
        label = "Withdrawal";
        kind = "withdrawal";
    }

    money_format(amount, money1, sizeof(money1));
    money_format(balanceAfter, money2, sizeof(money2));

    /* a row with strange letters in it is skipped */
    if (!plain(date) || !plain(money1) || !plain(money2))
        return 1;

    /* the reference is a link to the receipt, the number is the same one the receipt page shows */
    length = snprintf(row, sizeof(row),
                      "<tr data-type=\"%s\">"
                      "<td>%s</td>"
                      "<td class=\"ref\"><a href=\"receipt.html?id=%d\">TXN-%ld</a></td>"
                      "<td><span class=\"tx-type %s\">%s</span></td>"
                      "<td class=\"num %s\">%s $%s</td>"
                      "<td class=\"num\">$%s</td></tr>\n",
                      kind, date, id, 100000L + id, kind, label,
                      way > 0 ? "pos" : "neg", way > 0 ? "+" : "-", money1, money2);

    if (length < 0 || length >= (int)sizeof(row) || *n + length >= size)
        return 0;

    memcpy(html + *n, row, (size_t)length);
    *n += length;
    html[*n] = '\0';
    return 1;
}

int history_rows(Database *db, int userId, char *html, int size)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER id = userId;
    SQLINTEGER transactionId = 0;
    SQLINTEGER way = 0;
    SQLLEN len;
    char type[20];
    char amount[40];
    char date[16];
    char balanceAfter[40];
    int n = 0;

    html[0] = '\0';

    /* the ? is the user number, it comes from the wristband and never from the browser */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ret = SQLExecDirect(stmt, (SQLCHAR *)SQL_HISTORY, SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return HISTORYVIEW_ERROR;
    }

    while (1)
    {
        ret = SQLFetch(stmt);

        /* no more rows */
        if (ret == SQL_NO_DATA)
            break;

        if (!worked(ret))
        {
            show_error(stmt);
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return HISTORYVIEW_ERROR;
        }

        /* the columns must be read in order, one to six */
        SQLGetData(stmt, 1, SQL_C_SLONG, &transactionId, 0, &len);
        get_text(stmt, 2, type, sizeof(type));
        SQLGetData(stmt, 3, SQL_C_SLONG, &way, 0, &len);
        get_text(stmt, 4, amount, sizeof(amount));
        get_text(stmt, 5, date, sizeof(date));
        get_text(stmt, 6, balanceAfter, sizeof(balanceAfter));

        if (!add_row(html, size, &n, (int)transactionId, type, (int)way, amount, date, balanceAfter))
            break;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return HISTORYVIEW_OK;
}