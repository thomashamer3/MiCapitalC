#include "modules.h"
#include "../services/account_service.h"
#include "../services/goals_service.h"
#include "../services/stats_service.h"
#include "../services/yield_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>

static void line(const char *label, int64_t value, const char *color)
{
    printf("  ");
    con_cell(label, 34);
    printf("%s", color);
    con_cell(money_str(value, BASE_CURRENCY), -22);
    printf("%s\n", C_RESET);
}

void dashboard_show(void)
{
    Portfolio p;
    MonthStats m;
    Goal *goals;
    Tx *last;
    Ym month;
    Ymd today;
    int64_t interest, per_day;
    int n, day;
    ym_now(month);
    ymd_today(today);
    sscanf(today + 8, "%d", &day);
    if (portfolio_load(&p, NULL))
    {
        con_error();
        return;
    }
    if (month_stats(month, &m) || interest_accumulated(&interest) || yield_daily_total(&per_day))
    {
        con_error();
        portfolio_free(&p);
        return;
    }
    line("Patrimonio total", p.total, C_BOLD);
    line("Dinero disponible", p.available, C_GREEN);
    line("Dinero ahorrado", p.saved, C_CYAN);
    line("Ingresos del mes", m.income, C_GREEN);
    line("Gastos del mes", m.expense, C_RED);
    line("Generado por día este mes (neto)", (m.net + m.interest) / day, "");
    line("Rendimientos recibidos (total)", interest, C_GREEN);
    line("Interés diario ESTIMADO", per_day, C_DIM);
    printf("  ");
    con_cell("Tasa de ahorro del mes", 34);
    con_cell(m.income > 0 ? rate_str(m.saving_rate) : "sin ingresos", -22);
    putchar('\n');
    warn_missing_rates(p.missing + m.missing);
    portfolio_free(&p);

    if (goal_list(&goals, &n, 0) == 0)
    {
        int next = 0;
        /* La próxima compra es la de fecha más cercana; sin fechas, la de mayor prioridad. */
        for (int i = 1; i < n; i++)
            if (*goals[i].desired_date && (!*goals[next].desired_date || strcmp(goals[i].desired_date, goals[next].desired_date) < 0))
                next = i;
        if (n)
        {
            printf("\n  Próxima compra: %s (%s) ", goals[next].name, money_str(goals[next].target, goals[next].currency));
            con_bar(goals[next].saved, goals[next].target, 20);
            printf(" %s%s%s\n", rate_str(ratio_ppm(goals[next].saved, goals[next].target)),
                   *goals[next].desired_date ? " · para el " : "", *goals[next].desired_date ? ymd_human(goals[next].desired_date) : "");
        }
    }
    free(goals);
    print_reminders(7);
    printf("\n  Últimos movimientos\n");
    if (tx_list(&(TxFilter)
{
    .limit = 5
}, &last, &n)) con_error();
    else print_movements(last, n);
    free(last);
}
