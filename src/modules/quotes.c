#include "modules.h"
#include "../repositories/misc_repo.h"
#include "../repositories/rates_repo.h"
#include "../services/quotes_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *source_label(const char *s)
{
    return !strcmp(s, "bolsa") ? "MEP (bolsa)" : s;
}

static void latest(void)
{
    ExchangeRate *r;
    Indicator *list;
    int n;
    char source[24];
    if (exchange_rate_latest_all(&r, &n))
    {
        con_error();
        return;
    }
    if (n == 0) puts("  Sin cotizaciones guardadas. El programa funciona igual sin Internet.");
    for (int i = 0; i < n; i++)
    {
        printf("  ");
        con_cell(r[i].base, 4);
        con_cell(source_label(r[i].source), 18);
        printf("compra %s", fx_str(r[i].rate));
        if (r[i].sell) printf(" · venta %s", fx_str(r[i].sell));
        printf("  %s(%s)%s\n", C_DIM, iso_human(r[i].datetime), C_RESET);
    }
    free(r);
    if (indicator_list(NULL, "", &list, &n))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
        printf("  %s: %s (%s, %s)\n", !strcmp(list[i].name, "inflacion_mensual") ? "Inflación mensual" : "Tasa de depósitos a 30 días",
               rate_str(list[i].value), ymd_human(list[i].date), list[i].source);
    free(list);
    if (setting_get("fuente_dolar", "oficial", source, sizeof source) == 0)
        printf("  Tus dólares se valúan al precio de compra de: %s\n", source_label(source));
}

static void update(void)
{
    QuoteUpdate u[QUOTE_SOURCES];
    puts("  Consultando dolarapi.com y argentinadatos.com...");
    fflush(stdout);
    quotes_update(u);
    for (int i = 0; i < QUOTE_SOURCES; i++)
    {
        if (u[i].rc) con_warn("%s: %s", u[i].name, u[i].error);
        else con_ok("%s: %d datos", u[i].name, u[i].count);
    }
}

static int ask_currency(char *out, size_t size)
{
    if (!ask_text("Moneda (USD, EUR...)", out, size, 1)) return 0;
    for (char *p = out; *p; p++) *p = (char)toupper((unsigned char)*p);
    return 1;
}

static void manual(void)
{
    char currency[8];
    int64_t buy, sell;
    con_title("Cargar cotización a mano");
    if (ask_currency(currency, sizeof currency) && ask_fx("Compra en pesos", &buy) && ask_fx("Venta en pesos", &sell))
        con_result(quote_add_manual(currency, buy, sell), "Cotización guardada.");
}

static void manual_inflation(void)
{
    Ym ym;
    int64_t ppm;
    if (ask_month("Mes mm/aaaa [este mes]", ym) && ask_rate("Inflación del mes en %", &ppm))
        con_result(inflation_add_manual(ym, ppm), "Inflación guardada.");
}

static void history(void)
{
    char currency[8];
    ExchangeRate *r;
    int n;
    if (!ask_currency(currency, sizeof currency)) return;
    if (exchange_rate_history(currency, 40, &r, &n))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
        printf("  %s  %s: compra %s · venta %s\n", iso_human(r[i].datetime), source_label(r[i].source), fx_str(r[i].rate), fx_str(r[i].sell));
    if (n == 0) puts("  Sin datos.");
    free(r);
}

static void choose_source(void)
{
    static const char *const labels[] = {"Oficial", "MEP (bolsa)", "Blue", "Manual"};
    static const char *const codes[] = {"oficial", "bolsa", "blue", "manual"};
    int c;
    if (ask_choice("¿Con qué dólar valuar?", labels, 4, 0, &c)) con_result(setting_set("fuente_dolar", codes[c]), "Guardado.");
}

void quotes_menu(void)
{
    static const MenuItem items[] = {{"Actualizar por Internet", update}, {"Cargar cotización a mano", manual},
        {"Cargar inflación a mano", manual_inflation}, {"Historial de una moneda", history},
        {"Elegir con qué dólar valuar", choose_source}
    };
    con_menu("Cotizaciones y tasas", items, 5, latest, "Volver");
}
