#include "quotes_api.h"
#include "../../third_party/cjson/cJSON.h"
#include "../utils/util.h"
#include "http.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *text_of(const cJSON *obj, const char *key)
{
    const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj, key));
    return s ? s : "";
}

/* Número en millonésimas; 0 si falta o no es razonable. */
static int64_t micro_of(const cJSON *obj, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(v) && v->valuedouble > 0 && v->valuedouble < 1e9 ? llround(v->valuedouble * 1e6) : 0;
}

static cJSON *parse_array(const char *json)
{
    cJSON *root = cJSON_Parse(json);
    if (cJSON_IsArray(root)) return root;
    cJSON_Delete(root);
    fail("La respuesta no tiene el formato esperado.");
    return NULL;
}

int parse_exchange_rates(const char *json, ExchangeRate **out, int *n)
{
    cJSON *root = parse_array(json), *item;
    *out = NULL;
    *n = 0;
    if (!root) return -1;
    cJSON_ArrayForEach(item, root)
    {
        const char *currency = text_of(item, "moneda"), *house = text_of(item, "casa"), *when = text_of(item, "fechaActualizacion");
        int64_t buy = micro_of(item, "compra"), sell = micro_of(item, "venta"), epoch;
        if (strlen(currency) != 3 || strspn(currency, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != 3 || !strcmp(currency, "ARS") ||
                !*house || !(buy || sell))
            continue;
        *out = list_grow(*out, *n, sizeof **out);
        ExchangeRate *r = &(*out)[(*n)++];
        memset(r, 0, sizeof *r);
        strcpy(r->base, currency);
        strcpy(r->quote, "ARS");
        str_copy(r->source, sizeof r->source, house);
        r->rate = buy ? buy : sell;
        r->sell = sell;
        if (iso_epoch(when, &epoch) == 0 && epoch > 86400 * 365) iso_from_epoch(epoch, r->datetime); /* llega en UTC */
        else iso_now(r->datetime);
    }
    cJSON_Delete(root);
    return *n ? 0 : fail("La respuesta no trae cotizaciones válidas.");
}

int parse_indicator(const char *json, const char *name, double scale, Indicator **out, int *n)
{
    cJSON *root = parse_array(json), *item;
    *out = NULL;
    *n = 0;
    if (!root) return -1;
    cJSON_ArrayForEach(item, root)
    {
        const char *date = text_of(item, "fecha");
        const cJSON *value = cJSON_GetObjectItemCaseSensitive(item, "valor");
        Iso probe;
        if (strlen(date) != 10 || ymd_start_iso(date, probe) || !cJSON_IsNumber(value) || fabs(value->valuedouble) > 100000)
            continue;
        *out = list_grow(*out, *n, sizeof **out);
        Indicator *i = &(*out)[(*n)++];
        memset(i, 0, sizeof *i);
        str_copy(i->name, sizeof i->name, name);
        strcpy(i->source, "argentinadatos");
        strcpy(i->date, date);
        i->value = llround(value->valuedouble * scale);
    }
    cJSON_Delete(root);
    return *n ? 0 : fail("La respuesta no trae datos válidos.");
}

int api_exchange_rates(const char *url, ExchangeRate **out, int *n)
{
    char *body;
    *out = NULL;
    *n = 0;
    if (http_get(url, &body)) return -1;
    int rc = parse_exchange_rates(body, out, n);
    free(body);
    return rc;
}

int api_indicator(const char *url, const char *name, double scale, Indicator **out, int *n)
{
    char *body;
    *out = NULL;
    *n = 0;
    if (http_get(url, &body)) return -1;
    int rc = parse_indicator(body, name, scale, out, n);
    free(body);
    return rc;
}
