#include <stdio.h>
#include "db.h"

#define CONNECTION_TEXT \
    "Driver={ODBC Driver 17 for SQL Server};Server=localhost;Database=SmartBank;Trusted_Connection=yes;"

void db_show_error(SQLSMALLINT type, SQLHANDLE handle)
{
    SQLCHAR state[6], message[512];
    SQLINTEGER code;
    SQLSMALLINT length;

    SQLGetDiagRec(type, handle, 1, state, &code, message, sizeof message, &length);
    printf("Database error [%s] %s\n", state, message);
}

void db_disconnect(Database *db)
{
    if (db->dbc)
    {
        SQLDisconnect(db->dbc);
        SQLFreeHandle(SQL_HANDLE_DBC, db->dbc);
        db->dbc = NULL;
    }
    if (db->env)
    {
        SQLFreeHandle(SQL_HANDLE_ENV, db->env);
        db->env = NULL;
    }
}

int db_connect(Database *db)
{
    SQLRETURN ret;

    db->env = NULL;
    db->dbc = NULL;

    SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &db->env);
    SQLSetEnvAttr(db->env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);
    SQLAllocHandle(SQL_HANDLE_DBC, db->env, &db->dbc);

    ret = SQLDriverConnect(db->dbc, NULL, (SQLCHAR *)CONNECTION_TEXT, SQL_NTS,
                           NULL, 0, NULL, SQL_DRIVER_NOPROMPT);
    if (!SQL_SUCCEEDED(ret))
    {
        db_show_error(SQL_HANDLE_DBC, db->dbc);
        db_disconnect(db);                         // clean up if the connection failed
        return 0;
    }
    return 1;
}