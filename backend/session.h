#ifndef SESSION_H
#define SESSION_H

#include "db.h"
#include "hash.h"

/* makes a new wristband for a logged in user, token gets the code, size must be TOKEN_SIZE or more */
int session_create(Database *db, int userId, char *token, int size);

/* checks a wristband, gives 1 and the user number if it is good, and gives it 15 more minutes */
int session_check(Database *db, const char *token, int *userId);

/* throws a wristband away, used for log out */
void session_destroy(Database *db, const char *token);

#endif