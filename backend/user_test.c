#include <stdio.h>
#include "db.h"

int main(void)
{
    Database db;
    /* one question slip */
    SQLHSTMT stmt;
    SQLRETURN ret;
    /* boxes to hold the answer */
    SQLCHAR firstName[50];
    SQLCHAR lastName[50];
    SQLLEN len;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* make a new slip */
    SQLAllocHandle(SQL_HANDLE_STMT, db.dbc, &stmt);

    /* send the question to the database */
    ret = SQLExecDirect(stmt, (SQLCHAR *)"SELECT FirstName, LastName FROM Users WHERE UserId = 1", SQL_NTS);

    if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO)
    {
        printf("The question failed.\n");
    }
    else
    {
        /* move to the first row of the answer */
        ret = SQLFetch(stmt);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO)
        {
            /* take the names out of the answer */
            SQLGetData(stmt, 1, SQL_C_CHAR, firstName, sizeof(firstName), &len);
            SQLGetData(stmt, 2, SQL_C_CHAR, lastName, sizeof(lastName), &len);
            printf("User 1 is %s %s\n", firstName, lastName);
        }
        else
        {
            printf("No user found.\n");
        }
    }

    /* throw the slip away */
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    db_disconnect(&db);

    return 0;
}