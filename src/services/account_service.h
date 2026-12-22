#ifndef ACCOUNT_SERVICE_H
#define ACCOUNT_SERVICE_H
#include "../repositories/accounts_repo.h"
#define BASE_CURRENCY "ARS"

typedef struct
{
    Account account;
    int64_t balance, reserved; /* en la moneda de la cuenta */
    int64_t base;              /* saldo en pesos */
    int has_rate;              /* 0: falta la cotización y no se suma */
} AccountStatus;

typedef struct
{
    AccountStatus *items;
    int n;
    int64_t total, available, saved; /* en pesos; total = available + saved */
    int missing;                     /* cuentas con saldo y sin cotización */
} Portfolio;

int portfolio_load(Portfolio *p, const char *until_iso); /* NULL = ahora */
void portfolio_free(Portfolio *p);
int to_base(const char *currency, int64_t cents, const char *iso, int64_t *out, int *found);
int currency_valid(const char *code);

int account_create(Account *a);
int account_edit(const Account *a);
int account_close(int64_t id);       /* archiva; exige saldo cero */
int account_free_balance(int64_t id, int64_t except_goal, int64_t *out); /* saldo sin lo apartado */
int snapshot_take(void);
int snapshot_daily(void);            /* una por día */
#endif
