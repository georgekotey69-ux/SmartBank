#ifndef MONEY_H
#define MONEY_H

/* turns 5250.00 into 5,250.00, and .50 into 0.50, out should have at least 40 bytes of room */
void money_format(const char *raw, char *out, int size);

#endif