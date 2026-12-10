/* the tools odbc needs */
#include <stdio.h>
#include <windows.h>
#include <sql.h>
#include <sqlext.h>

int main(void){
   /* the workspace odbc gives us */
    SQLHENV env;
    /* keeps the result of each odbc call */
    SQLRETURN ret;
    
    /* ask odbc to make the workspace */
    ret = SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env);
    if(ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO)
       printf("ODBC environment created\n");
    else
       printf("Could not create ODBC environment\n");

   /* tell odbc to use version 3 */
    ret = SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (void *) SQL_OV_ODBC3, 0);
    if(ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO)
       printf("ODBC version set\n");
    else
       printf("Could not set ODBC version\n");
   
   /* the line to the database */
   SQLHDBC dbc;
    
   /* make the line */
    ret = SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc);
    if(ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO)
       printf("Connection handle created\n");
    else
       printf("Could not create connection handle\n");
   
   /* the name of the dsn we set up */
    SQLCHAR connStr[] = "DSN=SmartBank;";

   /* dial the database */
    ret = SQLDriverConnect(dbc, NULL, connStr, SQL_NTS, NULL, 0, NULL, SQL_DRIVER_NOPROMPT);

    if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO){
        printf("Connected to SmartBank database\n");
    SQLDisconnect(dbc);}
    
    else{
    SQLCHAR state[6];
    SQLCHAR message[512];
    SQLINTEGER native;
    SQLSMALLINT len;

    printf("Could not connect to database\n");

   /* if it fails, ask odbc why */
    SQLGetDiagRec(SQL_HANDLE_DBC, dbc, 1, state, &native, message, sizeof(message), &len);

    printf("State: %s\n", state);
    printf("Error: %s\n", message);}   

    /* free the line first, then the workspace */
    SQLFreeHandle(SQL_HANDLE_DBC, dbc);

    SQLFreeHandle(SQL_HANDLE_ENV, env);

    return 0;
}
