#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "validate.h"

/* password needs 8+ letters, a capital, a number and a sign */
int validate_password(const char *password)
{
    /* they start at 0, meaning not found yet */
    int hasUpper = 0;
    int hasNumber = 0;
    int hasSpecial = 0;
    int i;

        /* too short, stop here */
    if (strlen(password) < 8)
        return 0;

        /* look at each letter one by one */
    for (i = 0; password[i] != '\0'; i++)
    {
        if (isupper((unsigned char)password[i]))
            hasUpper = 1;
        else if (isdigit((unsigned char)password[i]))
            hasNumber = 1;
        else if (ispunct((unsigned char)password[i]))
            hasSpecial = 1;
    }

        /* all three must be found */
    return hasUpper && hasNumber && hasSpecial;
}

/* email needs an @, no spaces, and a dot after the @ */
int validate_email(const char *email)
{
        /* find the @ */
    const char *at = strchr(email, '@');
    const char *dot;

    if (at == NULL || at == email)
        return 0;

    if (strchr(email, ' ') != NULL)
        return 0;

            /* the last dot must come after the @ */
    dot = strrchr(at, '.');

    if (dot == NULL || dot == at + 1 || dot[1] == '\0')
        return 0;

    return 1;
}

/* name can only have letters, spaces, - and ' */
int validate_name(const char *name)
{
    int i;

    if (name[0] == '\0')
        return 0;

    for (i = 0; name[i] != '\0'; i++)
    {
        char c = name[i];

        if (!isalpha((unsigned char)c) && c != ' ' && c != '-' && c != '\'')
            return 0;
    }

    return 1;
}

/* gets today's date as a number like 20261112 */
static int today_number(void)
{
    time_t now = time(NULL);
    struct tm *today = localtime(&now);

    return (today->tm_year + 1900) * 10000 + (today->tm_mon + 1) * 100 + today->tm_mday;
}

/* turns 1998-05-20 into the number 19980520 */
static int date_number(const char *date)
{
    return atoi(date) * 10000 + atoi(date + 5) * 100 + atoi(date + 8);
}

/* checks the date is real (no 31st of february) and not in the future */
int validate_date(const char *date)
{
        /* how many days each month has */
    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int year, month, day, i;

    if (strlen(date) != 10 || date[4] != '-' || date[7] != '-')
        return 0;

    for (i = 0; i < 10; i++)
    {
        if (i != 4 && i != 7 && !isdigit((unsigned char)date[i]))
            return 0;
    }

    year = atoi(date);
    month = atoi(date + 5);
    day = atoi(date + 8);

    if (year < 1900 || month < 1 || month > 12)
        return 0;

            /* leap year makes february 29 days */
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
        daysInMonth[1] = 29;

    if (day < 1 || day > daysInMonth[month - 1])
        return 0;

    if (date_number(date) > today_number())
        return 0;

    return 1;
}

/* this helps control the age, adds 18 years to the birth date and compares with today */
int validate_adult(const char *date)
{
    return date_number(date) + 180000 <= today_number();
}

/* checks money like 25 or 25.50, more than 0, max 2 decimals, max 1000000 */
int validate_amount(const char *amount)
{
    int i = 0;
    int digitsBefore = 0;
    int digitsAfter = 0;
    int notZero = 0;

    /* digits before the dot */
    while (isdigit((unsigned char)amount[i]))
    {
        if (amount[i] != '0')
            notZero = 1;

        digitsBefore++;
        i++;
    }

    /* the dot is optional, but if it's there we need 1 or 2 digits after it */
    if (amount[i] == '.')
    {
        i++;

        while (isdigit((unsigned char)amount[i]))
        {
            if (amount[i] != '0')
                notZero = 1;

            digitsAfter++;
            i++;
        }

        if (digitsAfter < 1 || digitsAfter > 2)
            return 0;
    }

    /* nothing else is allowed, so no minus sign, no letters, no spaces */
    if (amount[i] != '\0')
        return 0;

    if (digitsBefore == 0 || digitsBefore > 7)
        return 0;

    /* too big */
    if (atof(amount) > 1000000.0)
        return 0;

    /* 0 and 0.00 are not allowed */
    return notZero;
}
/* an account number must be exactly 10 digits */
int validate_account_number(const char *number)
{
    int i;

    if (strlen(number) != 10)
        return 0;

    for (i = 0; i < 10; i++)
    {
        if (!isdigit((unsigned char)number[i]))
            return 0;
    }

    return 1;
}