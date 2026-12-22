#ifndef PLANNING_SERVICE_H
#define PLANNING_SERVICE_H
#include "../repositories/misc_repo.h"

typedef struct
{
    int configured, months;
    int64_t account_id, monthly_expense, target, current, missing; /* en pesos */
    char account[64];
} EmergencyFund;
int emergency_load(EmergencyFund *e);
int emergency_configure(int months, int64_t account_id, int64_t monthly_expense); /* 0 = usar el promedio real */

enum { BUY_OK, BUY_USES_EMERGENCY, BUY_USES_SAVINGS, BUY_IMPOSSIBLE };
typedef struct
{
    int64_t total, available, protected_fund;  /* protected_fund: parte disponible que es fondo de emergencia */
    int64_t spendable;                         /* disponible sin tocar el fondo */
    int64_t total_after, available_after;
    int64_t of_total, of_available;            /* ppm */
    int64_t monthly_capacity, recovery_days;   /* -1 = con tu ahorro actual no se recupera */
    int capacity_months;
    int verdict;
} PurchaseCheck;
int purchase_check(int64_t price, PurchaseCheck *out);

int reminder_create(Reminder *r);
int reminder_complete(int64_t id); /* si se repite, pasa a la próxima fecha */
#endif
