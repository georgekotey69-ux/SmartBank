#ifndef TEMPLATE_H
#define TEMPLATE_H

/* one swap, every {{name}} in the page becomes the value.
   a value is made safe for html, so typed text can never become code.
   the one exception: a name that starts with html_ goes in as it is, only use that for text
   that C built itself from fixed pieces, never for anything a person typed */
typedef struct
{
    const char *name;
    const char *value;
} Swap;

/* reads a page from the frontend folder and swaps the {{names}} for the values.
   gives back new memory that the caller must free, or NULL if it failed.
   length gets the size of the finished page */
char *template_render(const char *root, const char *file, const Swap *swaps, int count, int *length);

/* makes text safe for html the same way, gives 1 if it fit in out and 0 if not */
int template_escape(const char *text, char *out, int size);

#endif