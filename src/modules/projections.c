#include "modules.h"
#include "../services/account_service.h"
#include "../services/projection_service.h"
#include "../services/stats_service.h"
#include "../utils/console.h"
#include "../utils/money.h"

static void notice(void)
{
    con_warn("Son estimaciones con las tasas y cotizaciones de hoy. No son promesas ni se guardan.");
}

static void table(ProjectionInput in)
{
    static const int horizons[] = {1, 3, 6, 12};
    ProjectionResult r;
    printf("  ");
    con_cell("Plazo", 10);
    con_cell("Tendrías", -22);
    con_cell("Cambio", -22);
    con_cell("Intereses estimados", -22);
    putchar('\n');
    for (int i = 0; i < 5; i++)
    {
        char label[24];
        int custom = i == 4;
        if (custom && (in.months == 1 || in.months == 3 || in.months == 6 || in.months == 12)) break;
        ProjectionInput q = in;
        if (!custom) q.months = horizons[i];
        if (project(&q, &r))
        {
            con_error();
            return;
        }
        snprintf(label, sizeof label, q.months == 1 ? "30 días" : "%d meses", q.months);
        printf("  ");
        con_cell(label, 10);
        con_cell(money_str(r.end, BASE_CURRENCY), -22);
        con_cell(money_str(r.end - r.start, BASE_CURRENCY), -22);
        con_cell(money_str(r.interest, BASE_CURRENCY), -22);
        putchar('\n');
    }
}

static void basic(void)
{
    Capacity c;
    if (capacity_load(&c))
    {
        con_error();
        return;
    }
    con_title("Si seguís como hasta ahora");
    printf("  Ahorro mensual usado: %s (%s)\n", money_str(c.net, BASE_CURRENCY),
           c.months ? "promedio de meses completos" : "solo el mes en curso");
    table((ProjectionInput)
    {
        .months = 12, .monthly_saving = c.net, .reinvest = 1
    });
    puts("\n  Sin ahorrar nada más:");
    table((ProjectionInput)
    {
        .months = 12, .reinvest = 1
    });
}

static int ask_optional_account(int64_t *id)
{
    Account a;
    *id = 0;
    if (!ask_yes("¿Ese dinero sale y entra en una cuenta con interés?")) return !con_eof();
    if (!pick_account("Cuenta", NULL, &a)) return 0;
    *id = a.id;
    return 1;
}

static void custom(void)
{
    ProjectionInput in = {0};
    con_title("Simular un escenario");
    if (!ask_signed_money("Ahorro por mes en pesos (0 si nada)", &in.monthly_saving) ||
            !ask_signed_money("Compra única hoy en pesos (0 si nada)", &in.purchase) || !ask_int("Meses", 1, 600, 12, &in.months) ||
            !ask_optional_account(&in.account_id))
        return;
    if (in.purchase < 0)
    {
        con_warn("La compra no puede ser negativa.");
        return;
    }
    puts("\n  Reinvirtiendo los intereses:");
    in.reinvest = 1;
    table(in);
    puts("\n  Sin reinvertirlos:");
    in.reinvest = 0;
    table(in);
    if (in.purchase)
    {
        puts("\n  Sin hacer la compra (reinvirtiendo):");
        in.purchase = 0;
        in.reinvest = 1;
        table(in);
    }
}

void projections_menu(void)
{
    static const MenuItem items[] = {{"Si seguís como hasta ahora", basic}, {"Simular un escenario (ahorro, compra, reinversión)", custom}};
    con_menu("Proyecciones", items, 2, notice, "Volver");
}
