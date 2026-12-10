#ifndef REGISTER_H
#define REGISTER_H

#include "db.h"

/* the answers register_user can give back */
#define REGISTER_OK 0
#define REGISTER_BAD_INPUT 1
#define REGISTER_EMAIL_TAKEN 2
#define REGISTER_ERROR 3
#define REGISTER_UNDERAGE 4

int register_user(Database *db, const char *firstName, const char *middleName,
                  const char *lastName, const char *dateOfBirth, const char *email,
                  const char *password, char *accountNumber);

#endif