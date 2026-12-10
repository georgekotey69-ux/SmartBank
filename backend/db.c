#include <stdio.h>
#include <string.h>
#include "db.h"

/* opens the line to the database */
int db_connect(Database *db)
{
    SQLRETURN ret;
    /* the dsn we made in odbc */
    SQLCHAR connStr[] = "DSN=SmartBank;";

    /* step 1: make the workspace */
    ret = SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &db->env);
    if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO)
        return 0;

    /* step 2: set the odbc version */
    ret = SQLSetEnvAttr(db->env, SQL_ATTR_ODBC_VERSION, (void *)SQL_OV_ODBC3, 0);
    if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO)
    {
        SQLFreeHandle(SQL_HANDLE_ENV, db->env);
        return 0;
    }

    /* step 3: make the line */
    ret = SQLAllocHandle(SQL_HANDLE_DBC, db->env, &db->dbc);
    if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO)
    {
        SQLFreeHandle(SQL_HANDLE_ENV, db->env);
        return 0;
    }

    /* step 4: dial the database */
    ret = SQLDriverConnect(db->dbc, NULL, connStr, SQL_NTS, NULL, 0, NULL, SQL_DRIVER_NOPROMPT);
    if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO)
    {
        SQLCHAR state[6];
        SQLCHAR message[512];
        SQLINTEGER native;
        SQLSMALLINT len;

        /* dialing failed, so print why */
        SQLGetDiagRec(SQL_HANDLE_DBC, db->dbc, 1, state, &native, message, sizeof(message), &len);
        printf("State: %s\n", state);
        printf("Error: %s\n", message);

        SQLFreeHandle(SQL_HANDLE_DBC, db->dbc);
        SQLFreeHandle(SQL_HANDLE_ENV, db->env);
        return 0;
    }

    /* all good */
    return 1;
}

/* closes the line and cleans up */
void db_disconnect(Database *db)
{
    SQLDisconnect(db->dbc);
    SQLFreeHandle(SQL_HANDLE_DBC, db->dbc);
    SQLFreeHandle(SQL_HANDLE_ENV, db->env);
}

/* says yes if the odbc call worked */
int worked(SQLRETURN ret)
{
    return ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO;
}

/* prints why the database said no */
void show_error(SQLHSTMT stmt)
{
    SQLCHAR state[6];
    SQLCHAR message[512];
    SQLINTEGER native;
    SQLSMALLINT len;

    if (worked(SQLGetDiagRec(SQL_HANDLE_STMT, stmt, 1, state, &native, message, sizeof(message), &len)))
        printf("Database error %s: %s\n", state, message);
}

/* puts a text value into a ? in our question */
void bind_text(SQLHSTMT stmt, int position, const char *value, SQLLEN *indicator)
{
    SQLULEN size = strlen(value);

    if (size == 0)
        size = 1;

    SQLBindParameter(stmt, position, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR,
                     size, 0, (SQLPOINTER)value, 0, indicator);
}

/* puts an amount like 25.50 into a ? */
void bind_amount(SQLHSTMT stmt, int position, const char *amount, SQLLEN *indicator)
{
    SQLBindParameter(stmt, position, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_DECIMAL,
                     18, 2, (SQLPOINTER)amount, 0, indicator);
}

/* keeps or undoes everything we did, then turns autosave back on */
void end_work(Database *db, int save)
{
    SQLEndTran(SQL_HANDLE_DBC, db->dbc, save ? SQL_COMMIT : SQL_ROLLBACK);
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_ON, 0);
}

/* reads one text column, if it's empty in the database we give back an empty string */
void get_text(SQLHSTMT stmt, int column, char *buffer, int size)
{
    SQLLEN len;

    SQLGetData(stmt, column, SQL_C_CHAR, buffer, size, &len);

    if (len == SQL_NULL_DATA)
        buffer[0] = '\0';
}