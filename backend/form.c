#include <string.h>
#include "form.h"

/* turns one hex letter into its number, gives -1 if it isn't one */
static int hex_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;

    return -1;
}

/* undoes what the browser did to one value, a + is a space and %40 is @ */
static int decode_value(const char *start, int length, char *out, int size)
{
    int i = 0;
    int n = 0;

    while (i < length)
    {
        char c = start[i];

        if (c == '+')
        {
            c = ' ';
        }
        else if (c == '%')
        {
            int high;
            int low;

            /* a % must have two hex letters after it */
            if (i + 2 >= length)
                return 0;

            high = hex_value(start[i + 1]);
            low = hex_value(start[i + 2]);

            if (high < 0 || low < 0)
                return 0;

            c = (char)(high * 16 + low);
            i += 2;
        }

        /* no hidden control letters, like a line break or a zero byte */
        if ((unsigned char)c < 32 || c == 127)
            return 0;

        /* too long for the box we were given */
        if (n >= size - 1)
            return 0;

        out[n++] = c;
        i++;
    }

    out[n] = '\0';
    return 1;
}

int form_get(const char *body, const char *name, char *out, int size)
{
    size_t nameLength = strlen(name);
    const char *p = body;

    out[0] = '\0';

    /* the form text is pieces joined by &, look at each piece */
    while (*p != '\0')
    {
        const char *end = strchr(p, '&');
        const char *equals;

        if (end == NULL)
            end = p + strlen(p);

        equals = memchr(p, '=', (size_t)(end - p));

        /* the name before the = must match exactly, not just start the same */
        if (equals != NULL && (size_t)(equals - p) == nameLength && strncmp(p, name, nameLength) == 0)
        {
            if (!decode_value(equals + 1, (int)(end - (equals + 1)), out, size))
            {
                out[0] = '\0';
                return 0;
            }

            return 1;
        }

        if (*end == '\0')
            break;

        p = end + 1;
    }

    return 0;
}