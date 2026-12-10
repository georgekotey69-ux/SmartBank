#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "template.h"

/* the biggest page we will make, in bytes */
#define MAX_PAGE 200000

/* reads a whole file into memory, gives NULL if it can't, the caller must free it */
static char *read_file(const char *path, int *size)
{
    FILE *file = fopen(path, "rb");
    long length;
    char *data;

    if (file == NULL)
        return NULL;

    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (length < 0 || length > MAX_PAGE)
    {
        fclose(file);
        return NULL;
    }

    data = malloc((size_t)length + 1);

    if (data == NULL)
    {
        fclose(file);
        return NULL;
    }

    *size = (int)fread(data, 1, (size_t)length, file);
    data[*size] = '\0';
    fclose(file);
    return data;
}

/* gives the safe version of one letter, & < > " ' become codes the browser shows as plain letters */
static const char *safe_piece(char c, char *one)
{
    if (c == '&')
        return "&amp;";
    if (c == '<')
        return "&lt;";
    if (c == '>')
        return "&gt;";
    if (c == '"')
        return "&quot;";
    if (c == '\'')
        return "&#39;";

    one[0] = c;
    one[1] = '\0';
    return one;
}

/* adds text to the end of the page, made safe so typed text can never become code */
static int add_safe(char *out, int *n, const char *text)
{
    const char *piece;
    char one[2];
    int length;

    for (; *text != '\0'; text++)
    {
        piece = safe_piece(*text, one);
        length = (int)strlen(piece);

        if (*n + length >= MAX_PAGE)
            return 0;

        memcpy(out + *n, piece, (size_t)length);
        *n += length;
    }

    return 1;
}

/* adds text exactly as it is, only for html that C built itself from fixed pieces */
static int add_raw(char *out, int *n, const char *text)
{
    int length = (int)strlen(text);

    if (*n + length >= MAX_PAGE)
        return 0;

    memcpy(out + *n, text, (size_t)length);
    *n += length;
    return 1;
}

int template_escape(const char *text, char *out, int size)
{
    const char *piece;
    char one[2];
    int n = 0;
    int length;

    for (; *text != '\0'; text++)
    {
        piece = safe_piece(*text, one);
        length = (int)strlen(piece);

        /* it does not fit in the box we were given */
        if (n + length >= size)
        {
            out[0] = '\0';
            return 0;
        }

        memcpy(out + n, piece, (size_t)length);
        n += length;
    }

    out[n] = '\0';
    return 1;
}

char *template_render(const char *root, const char *file, const Swap *swaps, int count, int *length)
{
    char path[300];
    char name[40];
    char *page;
    char *out;
    int size = 0;
    int n = 0;
    int i = 0;
    int j;
    int ok;

    snprintf(path, sizeof(path), "%s/%s", root, file);
    page = read_file(path, &size);

    if (page == NULL)
        return NULL;

    out = malloc(MAX_PAGE + 1);

    if (out == NULL)
    {
        free(page);
        return NULL;
    }

    while (i < size)
    {
        /* a swap spot looks like {{name}} */
        if (page[i] == '{' && i + 1 < size && page[i + 1] == '{')
        {
            const char *end = strstr(page + i + 2, "}}");

            if (end != NULL && (end - (page + i + 2)) < (int)sizeof(name))
            {
                int nameLength = (int)(end - (page + i + 2));

                memcpy(name, page + i + 2, (size_t)nameLength);
                name[nameLength] = '\0';

                /* find the value that goes with this name */
                for (j = 0; j < count; j++)
                {
                    if (strcmp(swaps[j].name, name) == 0)
                    {
                        /* html_ names go in as they are, everything else is made safe */
                        if (strncmp(name, "html_", 5) == 0)
                            ok = add_raw(out, &n, swaps[j].value);
                        else
                            ok = add_safe(out, &n, swaps[j].value);

                        if (!ok)
                        {
                            free(page);
                            free(out);
                            return NULL;
                        }

                        break;
                    }
                }

                /* a name we don't know is swapped for nothing */
                i = (int)(end - page) + 2;
                continue;
            }
        }

        if (n >= MAX_PAGE)
        {
            free(page);
            free(out);
            return NULL;
        }

        out[n++] = page[i++];
    }

    out[n] = '\0';
    free(page);
    *length = n;
    return out;
}