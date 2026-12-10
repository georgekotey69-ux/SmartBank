#include <stdio.h>
#include "hash.h"

int main(void)
{
    char stored[HASH_SIZE];

    /* scramble a password */
    if (!hash_password("Ama@1234", stored))
    {
        printf("Hashing failed\n");
        return 1;
    }

    printf("Saved text: %s\n", stored);
    /* this one should be 1 */
    printf("Right password: %d\n", hash_verify("Ama@1234", stored));
    /* this one should be 0 */
    printf("Wrong password: %d\n", hash_verify("Ama@12345", stored));

    return 0;
}