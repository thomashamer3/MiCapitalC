#include "rates_repo.h"
#include "../database/db.h"
#include "../utils/util.h"
#include <stdlib.h>

typedef struct
{
    InterestRate *v;
    int n;
} RateList;

static int rate_row(sqlite3_stmt *st, void *ctx)
{
    RateList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    InterestRate *r = &l->v[l->n++];
    r->id = sqlite3_column_int64(st, 0);
    r->account_id = sqlite3_column_int64(st, 1);
    r->rate = sqlite3_column_int64(st, 2);
    db_col(st, 3, r->type, sizeof r->type);
    db_col(st, 4, r->valid_from, sizeof r->valid_from);
    return 0;
}

#define RATE_COLS "SELECT id,account_id,rate,rate_type,valid_from FROM interest_rates WHERE account_id=?1 "

int interest_rate_set(int64_t account_id, int64_t ppm, const char *type, const char *valid_from)
{
    return db_run("INSERT INTO interest_rates(account_id,rate,rate_type,valid_from) VALUES(?,?,?,?)"
                  " ON CONFLICT(account_id,valid_from) DO UPDATE SET rate=excluded.rate,rate_type=excluded.rate_type",
                  "llss", account_id, ppm, type, valid_from);
}

int interest_rate_list(int64_t account_id, InterestRate **out, int *n)
{
    RateList l = {0};
    int rc = db_each(rate_row, &l, RATE_COLS "ORDER BY valid_from", "l", account_id);
    *out = l.v;
    *n = l.n;
    return rc;
}

int interest_rate_at(int64_t account_id, const char *ymd, InterestRate *out, int *found)
{
    RateList l = {0};
    int rc = db_each(rate_row, &l, RATE_COLS "AND valid_from<=?2 ORDER BY valid_from DESC LIMIT 1", "ls", account_id, ymd);
    *found = rc == 0 && l.n > 0;
    if (*found) *out = l.v[0];
    free(l.v);
    return rc;
}

typedef struct
{
    ExchangeRate *v;
    int n;
} FxList;

static int fx_row(sqlite3_stmt *st, void *ctx)
{
    FxList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    ExchangeRate *r = &l->v[l->n++];
    db_col(st, 0, r->base, sizeof r->base);
    db_col(st, 1, r->quote, sizeof r->quote);
    r->rate = sqlite3_column_int64(st, 2);
    r->sell = sqlite3_column_int64(st, 3);
    db_col(st, 4, r->datetime, sizeof r->datetime);
    db_col(st, 5, r->source, sizeof r->source);
    return 0;
}

#define FX_COLS "SELECT base_currency,quote_currency,rate,sell_rate,datetime,source FROM exchange_rates "

int exchange_rate_add(const ExchangeRate *r)
{
    return db_run("INSERT OR IGNORE INTO exchange_rates(base_currency,quote_currency,rate,sell_rate,datetime,source)"
                  " VALUES(?,?,?,?,?,?)", "ssllss", r->base, r->quote, r->rate, r->sell, r->datetime, r->source);
}

int exchange_rate_latest(const char *base, const char *until_iso, const char *source, ExchangeRate *out, int *found)
{
    FxList l = {0};
    int rc = db_each(fx_row, &l,
                     FX_COLS "WHERE base_currency=?1 AND quote_currency='ARS' AND unixepoch(datetime)<=unixepoch(?2)"
                     " ORDER BY source=?3 DESC,unixepoch(datetime) DESC LIMIT 1", "sss", base, until_iso, source);
    *found = rc == 0 && l.n > 0;
    if (*found) *out = l.v[0];
    free(l.v);
    return rc;
}

int exchange_rate_latest_all(ExchangeRate **out, int *n)
{
    FxList l = {0};
    int rc = db_each(fx_row, &l,
                     "SELECT base_currency,quote_currency,rate,sell_rate,datetime,source,max(unixepoch(datetime))"
                     " FROM exchange_rates GROUP BY base_currency,quote_currency,source ORDER BY base_currency<>'USD',base_currency,source", "");
    *out = l.v;
    *n = l.n;
    return rc;
}

int exchange_rate_history(const char *base, int limit, ExchangeRate **out, int *n)
{
    FxList l = {0};
    int rc = db_each(fx_row, &l, FX_COLS "WHERE base_currency=? ORDER BY unixepoch(datetime) DESC LIMIT ?", "si", base, limit);
    *out = l.v;
    *n = l.n;
    return rc;
}

int indicator_set(const Indicator *i)
{
    Iso now;
    iso_now(now);
    return db_run("INSERT INTO indicators(name,date,value,source,saved_at) VALUES(?,?,?,?,?)"
                  " ON CONFLICT(name,date) DO UPDATE SET value=excluded.value,source=excluded.source,saved_at=excluded.saved_at",
                  "sslss", i->name, i->date, i->value, i->source, now);
}

typedef struct
{
    Indicator *v;
    int n;
} IndicatorList;

static int indicator_row(sqlite3_stmt *st, void *ctx)
{
    IndicatorList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Indicator *i = &l->v[l->n++];
    db_col(st, 0, i->name, sizeof i->name);
    db_col(st, 1, i->date, sizeof i->date);
    i->value = sqlite3_column_int64(st, 2);
    db_col(st, 3, i->source, sizeof i->source);
    return 0;
}

int indicator_list(const char *name, const char *from, Indicator **out, int *n)
{
    IndicatorList l = {0};
    int rc = name ? db_each(indicator_row, &l, "SELECT name,date,value,source FROM indicators WHERE name=? AND date>=? ORDER BY date", "ss", name, from)
             : db_each(indicator_row, &l, "SELECT name,max(date),value,source FROM indicators GROUP BY name ORDER BY name", "");
    *out = l.v;
    *n = l.n;
    return rc;
}
