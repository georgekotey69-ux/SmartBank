#ifndef DASHBOARD_H
#define DASHBOARD_H

#include "db.h"

/* the answers dashboard_get can give back */
#define DASHBOARD_OK 0
#define DASHBOARD_ERROR 1

/* everything the dashboard page needs, ready to put in the page */
typedef struct
{
    char name[110];
    char accountNumber[11];
    char balanceRaw[32];
    char balance[40];
    char rows[6000];
} DashboardData;

/* gets the name, account number, balance and the 5 newest records for one logged in user */
int dashboard_get(Database *db, int userId, DashboardData *data);

#endif