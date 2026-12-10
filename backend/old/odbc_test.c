#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <stdio.h>

int main(void)
{
    SQLHENV env;

    if (SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env)))
        printf("ODBC is ready.\n");
    else
        printf("ODBC failed.\n");

    SQLFreeHandle(SQL_HANDLE_ENV, env);
    return 0;
}