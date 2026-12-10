#include <stdio.h>
#include "validate.h"

int main(void)
{
    /* 1 means good, 0 means bad */
    printf("Password Ama@1234: %d\n", validate_password("Ama@1234"));
    printf("Password password: %d\n", validate_password("password"));
    printf("Email ama@example.com: %d\n", validate_email("ama@example.com"));
    printf("Email ama.com: %d\n", validate_email("ama.com"));
    printf("Name Ama: %d\n", validate_name("Ama"));
    printf("Name Ama5: %d\n", validate_name("Ama5"));

    return 0;
}