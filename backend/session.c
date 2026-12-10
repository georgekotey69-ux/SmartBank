#include <string.h>
#include <ctype.h>
#include "session.h"

/* a wristband code is exactly 64 letters and numbers from a to f, anything else is junk */
static int token_ok(const char *token)
{
    int i;

    if (strlen(token) != 64)
        return 0;

    for (i = 0; i < 64; i++)
    {
        if (!isxdigit((unsigned char)token[i]))
            return 0;
    }

    return 1;
}

int session_create(Database *db, int userId, char *token, int size)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLINTEGER id = userId;
    char hash[TOKEN_SIZE];
    int ok;

    if (size < TOKEN_SIZE)
        return 0;

    /* make the long random code, and a scrambled copy of it to save */
    if (!hash_new_token(token) || !hash_token(token, hash))
        return 0;

    /* throw away old wristbands nobody can use any more */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLExecDirect(stmt, (SQLCHAR *)"DELETE FROM Sessions WHERE ExpiresAt < SYSDATETIME()", SQL_NTS);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* save the scrambled copy, it runs out after 15 minutes if it isn't used */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, hash, &nts);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ok = worked(SQLExecDirect(stmt,
        (SQLCHAR *)"INSERT INTO Sessions (TokenHash, UserID, ExpiresAt) "
                   "VALUES (?, ?, DATEADD(MINUTE, 15, SYSDATETIME()))",
        SQL_NTS));

    if (!ok)
        show_error(stmt);

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return ok;
}

int session_check(Database *db, const char *token, int *userId)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLLEN len;
    SQLINTEGER id = 0;
    char hash[TOKEN_SIZE];
    int found = 0;

    if (!token_ok(token) || !hash_token(token, hash))
        return 0;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, hash, &nts);

    /* in one command: find the wristband, make sure it hasn't run out (15 minutes without use,
       or 8 hours since it was made), make sure the person is still active, and give it 15 more minutes */
    if (worked(SQLExecDirect(stmt,
            (SQLCHAR *)"UPDATE Sessions SET LastSeenAt = SYSDATETIME(), ExpiresAt = DATEADD(MINUTE, 15, SYSDATETIME()) "
                       "OUTPUT INSERTED.UserID "
                       "WHERE TokenHash = ? AND ExpiresAt > SYSDATETIME() "
                       "AND CreatedAt > DATEADD(HOUR, -8, SYSDATETIME()) "
                       "AND UserID IN (SELECT UserId FROM Users WHERE Status = 'Active')",
            SQL_NTS)) && worked(SQLFetch(stmt)))
    {
        SQLGetData(stmt, 1, SQL_C_SLONG, &id, 0, &len);
        *userId = id;
        found = 1;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return found;
}

void session_destroy(Database *db, const char *token)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    char hash[TOKEN_SIZE];

    if (!token_ok(token) || !hash_token(token, hash))
        return;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, hash, &nts);
    SQLExecDirect(stmt, (SQLCHAR *)"DELETE FROM Sessions WHERE TokenHash = ?", SQL_NTS);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
}