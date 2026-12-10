#ifndef HISTORYVIEW_H
#define HISTORYVIEW_H

#include "db.h"

/* the answers history_rows can give back */
#define HISTORYVIEW_OK 0
#define HISTORYVIEW_ERROR 1

/* how many records the page shows at most */
#define HISTORYVIEW_MAX 100

/* how much room the caller must give for the finished rows, 100 rows need about 30000 */
#define HISTORYVIEW_BYTES 60000

/* builds the table rows for the history page, newest first, for one logged in user.
   the rows are html built from fixed pieces, so they can go in the page with the html_ rule */
int history_rows(Database *db, int userId, char *html, int size);

#endif