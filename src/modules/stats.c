#include "modules.h"
#include "../services/account_service.h"
#include "../services/stats_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include <stdlib.h>
#include <string.h>

#define MONTHS 12

static void months(void)
{
    MonthStats s[MONTHS];
    Ym now, ym[MONTHS];
    int64_t max = 1;
    int missing = 0;
    ym_now(now);
    for (int i = 0; i < MONTHS; i++)
    {
        ym_add(now, i - MONTHS + 1, ym[i]);
        if (month_stats(ym[i], &s[i]))
        {
            con_error();
            return;
        }
        if (s[i].income > max) max = s[i].income;
        if (s[i].expense > max) max = s[i].expense;
        missing += s[i].missing;
    }
    con_title("Ingresos, gastos y ahorro por mes");
    for (int i = 0; i < MONTHS; i++)
    {
        printf("  %s%s%s   ahorro %s%s\n    ingresos ", C_BOLD, ym_human(ym[i]), C_RESET, money_str(s[i].net, BASE_CURRENCY),
               s[i].income > 0 ? "" : " (sin ingresos)");
        con_bar(s[i].income, max, 24);
        printf(" %s%s%s\n    gastos   ", C_GREEN, money_str(s[i].income, BASE_CURRENCY), C_RESET);
        con_bar(s[i].expense, max, 24);
        printf(" %s%s%s\n", C_RED, money_str(s[i].expense, BASE_CURRENCY), C_RESET);
        if (s[i].income > 0) printf("    tasa de ahorro %s", rate_str(s[i].saving_rate));
        if (s[i].income > 0 && i > 0 && s[i - 1].income > 0)
            printf(" (%s que el mes anterior)", s[i].saving_rate > s[i - 1].saving_rate ? "más" : s[i].saving_rate < s[i - 1].saving_rate ? "menos" : "igual");
        if (s[i].income > 0) putchar('\n');
    }
    warn_missing_rates(missing);
}

static void wealth(void)
{
    int64_t v[MONTHS], max = 1;
    Ym now, ym;
    int missing = 0, m;
    con_title("Evolución del patrimonio (fin de cada mes)");
    ym_now(now);
    for (int i = 0; i < MONTHS; i++)
    {
        ym_add(now, i - MONTHS + 1, ym);
        if (wealth_at_month_end(ym, &v[i], &m))
        {
            con_error();
            return;
        }
        missing += m;
        if (v[i] > max) max = v[i];
    }
    for (int i = 0; i < MONTHS; i++)
    {
        ym_add(now, i - MONTHS + 1, ym);
        printf("  %s ", ym_human(ym));
        con_bar(v[i], max, 30);
        printf(" %s\n", money_str(v[i], BASE_CURRENCY));
    }
    warn_missing_rates(missing);
}

static void compare(void)
{
    Ym a, b;
    MonthStats x, y;
    con_title("Comparar dos meses");
    if (!ask_month("Primer mes mm/aaaa [este mes]", a) || !ask_month("Segundo mes mm/aaaa [este mes]", b)) return;
    if (month_stats(a, &x) || month_stats(b, &y))
    {
        con_error();
        return;
    }
    const struct
    {
        const char *label;
        int64_t x, y;
    } rows[] = {{"Ingresos", x.income, y.income}, {"Gastos", x.expense, y.expense},
        {"Ahorro", x.net, y.net}, {"Intereses", x.interest, y.interest}
    };
    printf("  ");
    con_cell("", 12);
    con_cell(ym_human(a), -20);
    con_cell(ym_human(b), -20);
    con_cell("Diferencia", -20);
    putchar('\n');
    for (int i = 0; i < 4; i++)
    {
        printf("  ");
        con_cell(rows[i].label, 12);
        con_cell(money_str(rows[i].x, BASE_CURRENCY), -20);
        con_cell(money_str(rows[i].y, BASE_CURRENCY), -20);
        con_cell(money_str(rows[i].y - rows[i].x, BASE_CURRENCY), -20);
        putchar('\n');
    }
    printf("  ");
    con_cell("Tasa ahorro", 12);
    con_cell(x.income > 0 ? rate_str(x.saving_rate) : "-", -20);
    con_cell(y.income > 0 ? rate_str(y.saving_rate) : "-", -20);
    putchar('\n');
    warn_missing_rates(x.missing + y.missing);
}

static void yields(void)
{
    MonthStats s;
    Ym now, ym;
    int64_t total, v;
    int missing;
    con_title("Rendimiento acumulado (intereses recibidos)");
    ym_now(now);
    for (int i = MONTHS - 1; i >= 0; i--)
    {
        ym_add(now, -i, ym);
        if (month_stats(ym, &s))
        {
            con_error();
            return;
        }
        printf("  %s  %s\n", ym_human(ym), money_str(s.interest, BASE_CURRENCY));
    }
    if (interest_accumulated(&total) || wealth_at_month_end(now, &v, &missing))
    {
        con_error();
        return;
    }
    printf("  Total: %s (%s de tu patrimonio)\n", money_str(total, BASE_CURRENCY), rate_str(ratio_ppm(total, v)));
}

static void purchases(void)
{
    Tx *list;
    int n, count = 0;
    con_title("Compras realizadas");
    if (tx_list(&(TxFilter)
{
    .type = "gasto"
}, &list, &n)) con_error();
    else
    {
        for (int i = 0; i < n; i++) if (list[i].goal_id) list[count++] = list[i];
        print_movements(list, count);
    }
    free(list);
}

static void inflation(void)
{
    Ym from, now;
    int64_t ppm, start, end, needed_value;
    int found, needed, m1, m2;
    con_title("Comparación con la inflación");
    ym_now(now);
    if (!ask_month("Desde fin de mes mm/aaaa [este mes]", from)) return;
    if (strcmp(from, now) >= 0)
    {
        con_warn("Elegí un mes anterior al actual.");
        return;
    }
    if (inflation_between(from, now, &ppm, &found, &needed) || wealth_at_month_end(from, &start, &m1) || wealth_at_month_end(now, &end, &m2))
    {
        con_error();
        return;
    }
    printf("  Patrimonio: %s → %s (%s)\n", money_str(start, BASE_CURRENCY), money_str(end, BASE_CURRENCY), start > 0 ? rate_str(ratio_ppm(end - start, start)) : "-");
    printf("  Inflación acumulada: %s (%d de %d meses con dato)\n", rate_str(ppm), found, needed);
    if (found < needed) con_warn("Faltan meses de inflación: actualizá o cargá el dato en Cotizaciones.");
    if (money_convert(start, PPM + ppm, &needed_value))
    {
        con_error();
        return;
    }
    printf("  Para conservar el poder de compra necesitabas %s: %s %s\n", money_str(needed_value, BASE_CURRENCY),
           end >= needed_value ? "ganaste" : "perdiste", money_str(end >= needed_value ? end - needed_value : needed_value - end, BASE_CURRENCY));
    puts("  El patrimonio incluye lo que ahorraste, no solo intereses.");
    warn_missing_rates(m1 + m2);
}

void stats_menu(void)
{
    static const MenuItem items[] = {{"Ingresos, gastos y ahorro por mes", months}, {"Evolución del patrimonio", wealth},
        {"Comparar dos meses", compare}, {"Rendimiento acumulado", yields},
        {"Compras realizadas", purchases}, {"Comparación con la inflación", inflation}
    };
    con_menu("Estadísticas", items, 6, NULL, "Volver");
}
