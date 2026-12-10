#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <stdio.h>

void show_error(SQLSMALLINT type, SQLHANDLE handle)                  // prints WHY something failed
{
    SQLCHAR state[6], message[512];
    SQLINTEGER code;
    SQLSMALLINT length;

    SQLGetDiagRec(type, handle, 1, state, &code, message, sizeof message, &length);
    printf("Error [%s] %s\n", state, message);
}

int main(void)
{
    SQLHENV env;                                                     // the ODBC environment
    SQLHDBC dbc;                                                     // the connection
    SQLHSTMT stmt;                                                   // a statement, used to run SQL
    SQLRETURN ret;
    SQLCHAR first[51], last[51], email[255];                         // where the results will be stored
    int rows = 0;

    SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env);
    SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);
    SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc);

    ret = SQLDriverConnect(dbc, NULL, (SQLCHAR *)"Driver={ODBC Driver 17 for SQL Server};Server=localhost;Database=SmartBank;Trusted_Connection=yes;", SQL_NTS,   // connect through your DSN
                           NULL, 0, NULL, SQL_DRIVER_NOPROMPT);
    if (!SQL_SUCCEEDED(ret))
    {
        show_error(SQL_HANDLE_DBC, dbc);
        return 1;
    }
    printf("Connected to SmartBank.\n");

    SQLAllocHandle(SQL_HANDLE_STMT, dbc, &stmt);                     // read a test record
    ret = SQLExecDirect(stmt, (SQLCHAR *)"SELECT FirstName, LastName, Email FROM Users", SQL_NTS);
    if (!SQL_SUCCEEDED(ret))
    {
        show_error(SQL_HANDLE_STMT, stmt);
        return 1;
    }

    SQLBindCol(stmt, 1, SQL_C_CHAR, first, sizeof first, NULL);      // column 1 goes into first
    SQLBindCol(stmt, 2, SQL_C_CHAR, last,  sizeof last,  NULL);      // column 2 goes into last
    SQLBindCol(stmt, 3, SQL_C_CHAR, email, sizeof email, NULL);      // column 3 goes into email

    while (SQL_SUCCEEDED(SQLFetch(stmt)))                            // one row per loop
    {
        printf("%s %s - %s\n", first, last, email);
        rows++;
    }
    if (rows == 0)
        printf("No customers found.\n");

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    SQLDisconnect(dbc);
    SQLFreeHandle(SQL_HANDLE_DBC, dbc);
    SQLFreeHandle(SQL_HANDLE_ENV, env);
    return 0;
}