#include <stdio.h>
#include "db.h"

int main(void)
{
    Database db;

/* try to connect, stop if it fails */
    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }

    /* we only get here if it worked */
    printf("Connected using db.c\n");

    /* hang up */
    db_disconnect(&db);
    printf("Disconnected\n");

    return 0;
}