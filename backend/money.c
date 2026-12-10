#include <string.h>
#include "money.h"

void money_format(const char *raw, char *out, int size)
{
    char whole[24];
    const char *dot;
    int length;
    int n = 0;
    int i;

    if (size < 2)
    {
        if (size > 0)
            out[0] = '\0';

        return;
    }

    /* a minus sign stays at the front */
    if (*raw == '-')
    {
        out[n++] = '-';
        raw++;
    }

    /* the whole part is everything before the dot */
    dot = strchr(raw, '.');
    length = (dot != NULL) ? (int)(dot - raw) : (int)strlen(raw);

    /* .50 has nothing before the dot, so we put a 0 there */
    if (length == 0)
    {
        strcpy(whole, "0");
        length = 1;
    }
    else if (length < (int)sizeof(whole))
    {
        memcpy(whole, raw, (size_t)length);
        whole[length] = '\0';
    }
    else
    {
        /* too big to be money, give back nothing */
        out[0] = '\0';
        return;
    }

    /* add a comma after every group of 3 digits, counting from the right */
    for (i = 0; i < length && n < size - 2; i++)
    {
        out[n++] = whole[i];

        if (i < length - 1 && (length - i - 1) % 3 == 0)
            out[n++] = ',';
    }

    /* the cents, like .00 */
    if (dot != NULL)
    {
        while (*dot != '\0' && n < size - 1)
            out[n++] = *dot++;
    }

    out[n] = '\0';
}