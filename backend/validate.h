#ifndef VALIDATE_H
#define VALIDATE_H

/* each one gives back 1 if good and 0 if bad */
int validate_password(const char *password);
int validate_email(const char *email);
int validate_name(const char *name);
int validate_date(const char *date);
int validate_adult(const char *date);
int validate_amount(const char *amount);
int validate_account_number(const char *number);

#endif