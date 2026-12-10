#ifndef HASH_H
#define HASH_H

/* how much room the saved password text needs */
#define HASH_SIZE 128
/* how much room a session code needs, 64 letters and the end mark */
#define TOKEN_SIZE 65

/* scrambles a password, used when registering */
int hash_password(const char *password, char *out);
/* checks a typed password against the saved one, used when logging in */
int hash_verify(const char *password, const char *stored);
/* makes a long random code for a session, out needs TOKEN_SIZE room */
int hash_new_token(char *out);
/* scrambles a session code so we can save it, out needs TOKEN_SIZE room */
int hash_token(const char *token, char *out);

#endif