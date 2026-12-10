#ifndef DB_H
#define DB_H

#include <windows.h>
#include <sql.h>
#include <sqlext.h>

/* one box that holds the workspace and the line */
typedef struct
{
    SQLHENV env;
    SQLHDBC dbc;
} Database;

/* opens the line, gives back 1 if it worked and 0 if not */
int db_connect(Database *db);
/* closes the line and cleans up */
void db_disconnect(Database *db);

/* the small helpers every file uses, now there is only one copy of each */
int worked(SQLRETURN ret);
void show_error(SQLHSTMT stmt);
void bind_text(SQLHSTMT stmt, int position, const char *value, SQLLEN *indicator);
void bind_amount(SQLHSTMT stmt, int position, const char *amount, SQLLEN *indicator);
void end_work(Database *db, int save);
void get_text(SQLHSTMT stmt, int column, char *buffer, int size);

#endif