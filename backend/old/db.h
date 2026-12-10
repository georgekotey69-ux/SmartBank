#ifndef DB_H
#define DB_H

#include <windows.h>
#include <sql.h>
#include <sqlext.h>

typedef struct
{
    SQLHENV env;                                   // the ODBC environment
    SQLHDBC dbc;                                   // the open connection
} Database;

int  db_connect(Database *db);                     // returns 1 if connected, 0 if not
void db_disconnect(Database *db);
void db_show_error(SQLSMALLINT type, SQLHANDLE handle);

#endif