#ifndef FORM_H
#define FORM_H

/* finds one box in the form text, like first_name=Kofi&email=kofi%40mail.com
   gives 1 if it found it and it fits in out, and 0 if not */
int form_get(const char *body, const char *name, char *out, int size);

#endif