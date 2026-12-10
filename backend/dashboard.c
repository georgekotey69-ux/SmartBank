#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "dashboard.h"
#include "account.h"
#include "money.h"

/* finds the 5 newest records and works out the balance after each one:
   balance after = today's balance minus everything that happened after that record */
static const char *SQL_RECENT =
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
    "SELECT TOP (5) TransactionType, Way, CONVERT(varchar(32), Amount),"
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
static int add_row(char *html, int size, int *n, const char *type, int way,
                   const char *amount, const char *date, const char *balanceAfter)
{
    char money1[40];
    char money2[40];
    char row[500];
    const char *label = "Transfer";
    const char *cssClass = "transfer";
    int length;

    /* the words come from us, never from the database, so nothing strange can get in */
    if (strcmp(type, "Deposit") == 0)
    {
        label = "Deposit";
        cssClass = "deposit";
    }
    else if (strcmp(type, "Withdrawal") == 0)
    {
        label = "Withdrawal";
        cssClass = "withdrawal";
    }

    money_format(amount, money1, sizeof(money1));
    money_format(balanceAfter, money2, sizeof(money2));

    /* a row with strange letters in it is skipped */
    if (!plain(date) || !plain(money1) || !plain(money2))
        return 1;

    length = snprintf(row, sizeof(row),
                      "<tr><td>%s</td>"
                      "<td><span class=\"tx-type %s\">%s</span></td>"
                      "<td class=\"num %s\">%s $%s</td>"
                      "<td class=\"num\">$%s</td></tr>\n",
                      date, cssClass, label,
                      way > 0 ? "pos" : "neg", way > 0 ? "+" : "-", money1, money2);

    if (length < 0 || length >= (int)sizeof(row) || *n + length >= size)
        return 0;

    memcpy(html + *n, row, (size_t)length);
    *n += length;
    html[*n] = '\0';
    return 1;
}

int dashboard_get(Database *db, int userId, DashboardData *data)
{
    AccountInfo account;
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER id = userId;
    SQLINTEGER way = 0;
    SQLLEN len;
    char type[20];
    char amount[40];
    char date[16];
    char balanceAfter[40];
    int n = 0;

    data->rows[0] = '\0';

    /* the name, account number and balance */
    if (account_get(db, userId, &account) != ACCOUNT_OK)
        return DASHBOARD_ERROR;

    snprintf(data->name, sizeof(data->name), "%s %s", account.firstName, account.lastName);
    snprintf(data->accountNumber, sizeof(data->accountNumber), "%s", account.accountNumber);

    /* a balance like .50 loses its zero on the way, we put it back */
    if (account.balance[0] == '.')
        snprintf(data->balanceRaw, sizeof(data->balanceRaw), "0%s", account.balance);
    else
        snprintf(data->balanceRaw, sizeof(data->balanceRaw), "%s", account.balance);

    money_format(data->balanceRaw, data->balance, sizeof(data->balance));

    /* the 5 newest records, the ? is the user number */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ret = SQLExecDirect(stmt, (SQLCHAR *)SQL_RECENT, SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return DASHBOARD_ERROR;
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
            return DASHBOARD_ERROR;
        }

        get_text(stmt, 1, type, sizeof(type));
        SQLGetData(stmt, 2, SQL_C_SLONG, &way, 0, &len);
        get_text(stmt, 3, amount, sizeof(amount));
        get_text(stmt, 4, date, sizeof(date));
        get_text(stmt, 5, balanceAfter, sizeof(balanceAfter));

        if (!add_row(data->rows, sizeof(data->rows), &n, type, (int)way, amount, date, balanceAfter))
            break;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* nothing yet, show a friendly line instead of an empty table */
    if (n == 0)
        strcpy(data->rows, "<tr><td colspan=\"4\">No transactions yet.</td></tr>");

    return DASHBOARD_OK;
}