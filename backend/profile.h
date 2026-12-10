#ifndef PROFILE_H
#define PROFILE_H

#include "db.h"

/* the answers the profile functions can give back */
#define PROFILE_OK 0
#define PROFILE_WRONG_CURRENT 1
#define PROFILE_WEAK 2
#define PROFILE_SAME 3
#define PROFILE_ERROR 4
#define PROFILE_LOCKED 5

/* everything the profile page shows, ready to put in the page */
typedef struct
{
    char name[130];
    char accountNumber[11];
    char email[128];
    char dobText[32];
    char initials[4];
} ProfileData;

/* gets the name, account number, email and birth date for one logged in user */
int profile_get(Database *db, int userId, ProfileData *data);

/* changes the password of one logged in user, keepToken is the wristband in use, it stays logged in
   and every other wristband of this person is thrown away.
   5 wrong current passwords in a row lock this for 15 minutes */
int profile_change_password(Database *db, int userId, const char *current, const char *newPassword,
                            const char *keepToken);

#endif