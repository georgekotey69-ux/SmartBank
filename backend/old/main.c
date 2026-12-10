#include <stdio.h>
#include "db.h"

int main(void)
{
    Database db;

    if (!db_connect(&db))
    {
        printf("Could not connect to the database.\n");
        return 1;
    }
    printf("SmartBank backend connected.\n");

    db_disconnect(&db);
    return 0;
}