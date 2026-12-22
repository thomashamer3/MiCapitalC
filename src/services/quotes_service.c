#include "quotes_service.h"
#include "../api/quotes_api.h"
#include "../database/db.h"
#include "../utils/util.h"
#include "account_service.h"
#include <stdlib.h>
#include <string.h>

static int save_rates(const char *url, int *count)
{
    ExchangeRate *list = NULL;
    int rc = api_exchange_rates(url, &list, count);
    if (rc == 0 && (rc = db_begin()) == 0)
    {
        for (int i = 0; rc == 0 && i < *count; i++) rc = exchange_rate_add(&list[i]);
        rc = db_end(rc);
    }
    free(list);
    return rc;
}

static int save_series(const char *url, const char *name, double scale, int *count)
{
    Indicator *list = NULL;
    int rc = api_indicator(url, name, scale, &list, count);
    if (rc == 0 && (rc = db_begin()) == 0)
    {
        for (int i = 0; rc == 0 && i < *count; i++) rc = indicator_set(&list[i]);
        rc = db_end(rc);
    }
    free(list);
    return rc;
}

void quotes_update(QuoteUpdate out[QUOTE_SOURCES])
{
    static const char *names[QUOTE_SOURCES] = {"Dólar (oficial, MEP, blue y otros)", "Otras monedas", "Inflación mensual",
                                               "Tasa de depósitos a 30 días"
                                              };
    for (int i = 0; i < QUOTE_SOURCES; i++)
    {
        QuoteUpdate *u = &out[i];
        memset(u, 0, sizeof *u);
        u->name = names[i];
        u->rc = i == 0 ? save_rates(URL_DOLARES, &u->count)
                : i == 1 ? save_rates(URL_MONEDAS, &u->count)
                : i == 2 ? save_series(URL_INFLACION, "inflacion_mensual", INFLACION_SCALE, &u->count)
                : save_series(URL_TASA, "tasa_depositos_30_dias", TASA_SCALE, &u->count);
        if (u->rc) str_copy(u->error, sizeof u->error, err_msg());
    }
}

int quote_add_manual(const char *currency, int64_t buy, int64_t sell)
{
    ExchangeRate r = {.rate = buy, .sell = sell, .quote = BASE_CURRENCY, .source = "manual"};
    if (!currency_valid(currency) || !strcmp(currency, BASE_CURRENCY)) return fail("Escribí una moneda extranjera de tres letras: USD, EUR.");
    str_copy(r.base, sizeof r.base, currency);
    iso_now(r.datetime);
    return exchange_rate_add(&r);
}

int inflation_add_manual(const char *ym, int64_t ppm)
{
    Indicator i = {.name = "inflacion_mensual", .source = "manual", .value = ppm};
    snprintf(i.date, sizeof i.date, "%.7s-%02u", ym, ym_days(ym) % 100u);
    return indicator_set(&i);
}
