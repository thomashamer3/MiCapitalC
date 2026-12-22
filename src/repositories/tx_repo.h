#ifndef TX_REPO_H
#define TX_REPO_H
#include "../utils/dates.h"

typedef struct
{
    int64_t id, account_id, amount, transfer_id, goal_id, corrects_id;
    char account[64], currency[4], type[16];
    Iso datetime, created_at, voided_at;
    char description[160], category[64], notes[256], void_reason[160];
    char period[16], employer[64]; /* solo ingresos */
} Tx;

typedef struct
{
    int64_t account_id, goal_id, transfer_id;
    const char *type;  /* NULL = todos */
    const char *month; /* AAAA-MM o NULL */
    const char *from, *to; /* AAAA-MM-DD o NULL */
    int include_voided;
    int limit;         /* 0 = sin límite */
} TxFilter;

int tx_list(const TxFilter *f, Tx **out, int *n); /* más nuevo primero; liberar con free */
int tx_get(int64_t id, Tx *out);
int tx_insert(Tx *t);                 /* completa t->id; corre dentro de una transacción */
int income_detail_insert(const Tx *t);
int tx_mark_void(int64_t id, const char *when, const char *reason);
int tx_next_transfer(int64_t *out);
int tx_goal_expenses(int64_t goal_id, int64_t *count);
int tx_first_date(Ymd out);           /* primer dato cargado; "" si no hay */
int tx_interest_total(int64_t account_id, const char *month, int64_t *out);
int tx_last_interest(int64_t account_id, Iso out);
#endif
