#ifndef RATES_REPO_H
#define RATES_REPO_H
#include "../utils/dates.h"

typedef struct
{
    int64_t id, account_id, rate;
    char type[12];
    Ymd valid_from;
} InterestRate;
typedef struct
{
    int64_t rate, sell;
    char base[4], quote[4], source[24];
    Iso datetime;
} ExchangeRate;
typedef struct
{
    char name[48], source[24];
    Ymd date;
    int64_t value;
} Indicator;

int interest_rate_set(int64_t account_id, int64_t ppm, const char *type, const char *valid_from);
int interest_rate_list(int64_t account_id, InterestRate **out, int *n);  /* de vieja a nueva */
int interest_rate_at(int64_t account_id, const char *ymd, InterestRate *out, int *found);

int exchange_rate_add(const ExchangeRate *r);  /* si ya estaba, no la repite */
int exchange_rate_latest(const char *base, const char *until_iso, const char *source, ExchangeRate *out, int *found);
int exchange_rate_latest_all(ExchangeRate **out, int *n);   /* última de cada fuente */
int exchange_rate_history(const char *base, int limit, ExchangeRate **out, int *n);

int indicator_set(const Indicator *i);
int indicator_list(const char *name, const char *from, Indicator **out, int *n); /* name NULL = último de cada uno */
#endif
