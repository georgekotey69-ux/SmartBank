#ifndef LOCKOUT_H
#define LOCKOUT_H

#include "db.h"

/* after 5 wrong tries in a row, a key is locked for 15 minutes.
   a key is any short text that says who is trying: an account number, or pw5 for the password box of user 5.
   a key must be 19 letters or fewer */

/* gives 1 if the key is locked now, 0 if not, and -1 if the database failed */
int lockout_is_locked(Database *db, const char *key);

/* writes down one more wrong try, the 5th one in a row locks the key for 15 minutes */
void lockout_fail(Database *db, const char *key);

/* forgets the wrong tries, used after a right try */
void lockout_clear(Database *db, const char *key);

#endif