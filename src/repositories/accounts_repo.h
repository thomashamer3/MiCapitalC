#ifndef ACCOUNTS_REPO_H
#define ACCOUNTS_REPO_H
#include "../utils/dates.h"

typedef struct
{
    int64_t id, initial_balance;
    char name[64], type[16], currency[4];
    int available, archived;
    Iso created_at;
} Account;

int account_list(Account **out, int *n, int include_archived); /* liberar con free */
int account_get(int64_t id, Account *out);
int account_insert(const Account *a, int64_t *id);
int account_update(const Account *a); /* nombre, tipo, disponible, apertura, archivada */
int account_balance(int64_t id, int64_t until_epoch, int64_t *out);
int account_first_movement(int64_t id, int64_t *epoch); /* 0 si no hay */
int account_reserved(int64_t id, int64_t except_goal, int64_t *out); /* apartado para objetivos abiertos */
int account_reserved_for(int64_t id, int64_t goal, int64_t *out);
#endif
