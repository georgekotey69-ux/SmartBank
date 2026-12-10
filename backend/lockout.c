#include <stdio.h>
#include <string.h>
#include "lockout.h"

int lockout_is_locked(Database *db, const char *key)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLLEN len;
    SQLINTEGER count = 0;
    int result = -1;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, key, &nts);

    /* a row with a lock time in the future means this key is locked right now */
    if (worked(SQLExecDirect(stmt,
            (SQLCHAR *)"SELECT COUNT(*) FROM LoginAttempts WHERE AttemptKey = ? AND LockedUntil > SYSDATETIME()",
            SQL_NTS)) && worked(SQLFetch(stmt)))
    {
        SQLGetData(stmt, 1, SQL_C_SLONG, &count, 0, &len);
        result = count > 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return result;
}

void lockout_fail(Database *db, const char *key)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLLEN rows = 0;

    /* throw away old rows nobody needs, so the table can't grow forever */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLExecDirect(stmt, (SQLCHAR *)"DELETE FROM LoginAttempts WHERE LastFailedAt < DATEADD(DAY, -1, SYSDATETIME())", SQL_NTS);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* add one to the count, or start again at 1 if the last wrong try was more than 15 minutes ago.
       the 5th wrong try in a row sets a lock for 15 minutes */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, key, &nts);

    SQLExecDirect(stmt,
        (SQLCHAR *)"UPDATE LoginAttempts SET "
                   "FailedCount = CASE WHEN LastFailedAt < DATEADD(MINUTE, -15, SYSDATETIME()) THEN 1 ELSE FailedCount + 1 END, "
                   "LockedUntil = CASE WHEN (CASE WHEN LastFailedAt < DATEADD(MINUTE, -15, SYSDATETIME()) "
                   "THEN 1 ELSE FailedCount + 1 END) >= 5 THEN DATEADD(MINUTE, 15, SYSDATETIME()) ELSE NULL END, "
                   "LastFailedAt = SYSDATETIME() "
                   "WHERE AttemptKey = ?",
        SQL_NTS);

    SQLRowCount(stmt, &rows);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* nothing was updated, so this is the first wrong try for this key */
    if (rows == 0)
    {
        SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
        bind_text(stmt, 1, key, &nts);
        SQLExecDirect(stmt,
            (SQLCHAR *)"INSERT INTO LoginAttempts (AttemptKey, FailedCount, LastFailedAt) VALUES (?, 1, SYSDATETIME())",
            SQL_NTS);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    }
}

void lockout_clear(Database *db, const char *key)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, key, &nts);
    SQLExecDirect(stmt, (SQLCHAR *)"DELETE FROM LoginAttempts WHERE AttemptKey = ?", SQL_NTS);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
}