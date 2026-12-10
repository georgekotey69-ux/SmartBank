#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <bcrypt.h>
#include "hash.h"

/* turns raw bytes into letters and numbers we can read */
static void to_hex(const unsigned char *bytes, int count, char *out)
{
    int i;

    for (i = 0; i < count; i++)
        sprintf(out + i * 2, "%02x", bytes[i]);

    out[count * 2] = '\0';
}

/* sticks two pieces of text together */
static char *join(const char *a, const char *b)
{
    char *result = malloc(strlen(a) + strlen(b) + 1);

    if (result == NULL)
        return NULL;

    strcpy(result, a);
    strcat(result, b);
    return result;
}

/* the scrambler that comes with windows */
static int sha256(const char *text, unsigned char *out)
{
    NTSTATUS status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0,
                                 (PUCHAR)text, (ULONG)strlen(text), out, 32);
    return status == 0;
}

int hash_password(const char *password, char *out)
{
    unsigned char salt[16];
    unsigned char digest[32];
    char saltHex[33];
    char hashHex[65];
    char *combined;
    int ok;

    /* make a random salt */
    if (BCryptGenRandom(NULL, salt, sizeof(salt), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return 0;

    to_hex(salt, 16, saltHex);

    /* mix the salt with the password */
    combined = join(saltHex, password);
    if (combined == NULL)
        return 0;

    /* scramble it */
    ok = sha256(combined, digest);
    free(combined);

    if (!ok)
        return 0;

    to_hex(digest, 32, hashHex);

    /* save it as salt:scrambled */
    sprintf(out, "%s:%s", saltHex, hashHex);
    return 1;
}

int hash_verify(const char *password, const char *stored)
{
    unsigned char digest[32];
    char saltHex[33];
    char hashHex[65];
    char *combined;
    int ok;
    const char *colon = strchr(stored, ':');

    if (colon == NULL || colon - stored != 32)
        return 0;

    /* get the salt back out of the saved text */
    memcpy(saltHex, stored, 32);
    saltHex[32] = '\0';

    combined = join(saltHex, password);
    if (combined == NULL)
        return 0;

    ok = sha256(combined, digest);
    free(combined);

    if (!ok)
        return 0;

    /* scramble the typed password the same way and compare */
    to_hex(digest, 32, hashHex);
    return strcmp(colon + 1, hashHex) == 0;
}

/* makes a long random code, 32 random bytes written as 64 letters and numbers */
int hash_new_token(char *out)
{
    unsigned char bytes[32];

    if (BCryptGenRandom(NULL, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return 0;

    to_hex(bytes, 32, out);
    return 1;
}

/* scrambles a session code, no salt because the code is already long and random */
int hash_token(const char *token, char *out)
{
    unsigned char digest[32];

    if (!sha256(token, digest))
        return 0;

    to_hex(digest, 32, out);
    return 1;
}