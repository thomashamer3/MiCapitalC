#include "modules.h"
#include "../services/account_service.h"
#include "../services/goals_service.h"
#include "../services/planning_service.h"
#include "../services/stats_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static void time_left(const Goal *g, int64_t monthly)
{
    int64_t days = goal_days_left(g->target - g->saved, monthly);
    if (days == 0) puts("      Ya tenés el dinero.");
    else if (days < 0) puts("      Con tu ahorro actual no se puede estimar cuándo llegás.");
    else printf("      Faltan unos %lld días (cerca de %s meses) si destinás todo tu ahorro mensual.\n", (long long)days,
                    fx_str(days * 12 * PPM / 365));
}

static void list_goals(int all)
{
    Goal *list;
    Capacity cap;
    Ymd today;
    Iso now;
    int n, found;
    iso_now(now);
    ymd_today(today);
    if (capacity_load(&cap))
    {
        con_error();
        return;
    }
    if (goal_list(&list, &n, all))
    {
        con_error();
        return;
    }
    if (n == 0) puts("  Todavía no hay objetivos.");
    else printf("  Ahorro mensual de referencia: %s\n", money_str(cap.net, BASE_CURRENCY));
    for (int i = 0; i < n; i++)
    {
        Goal *g = &list[i];
        printf("\n  %s%s%s · prioridad %s · %s%s%s\n      ", C_BOLD, g->name, C_RESET, priority_label(g->priority),
               goal_status_label(g->status), *g->category ? " · " : "", g->category);
        con_bar(g->saved, g->target, 24);
        printf(" %s de %s (%s)\n", money_str(g->saved, g->currency), money_str(g->target, g->currency), rate_str(ratio_ppm(g->saved, g->target)));
        if (!goal_is_open(g))
        {
            printf("      Cerrado el %s\n", iso_human(g->closed_at));
            continue;
        }
        int64_t unit;
        /* La capacidad está en pesos: se pasa a la moneda del objetivo. */
        if (to_base(g->currency, 100, now, &unit, &found))
        {
            con_error();
            break;
        }
        if (found && unit > 0) time_left(g, (int64_t)((__int128)cap.net * 100 / unit));
        else printf("      Falta la cotización de %s para estimar el tiempo.\n", g->currency);
        if (*g->desired_date)
        {
            int64_t days = ymd_number(g->desired_date) - ymd_number(today), remaining = g->target - g->saved;
            printf("      Fecha deseada: %s", ymd_human(g->desired_date));
            if (days > 0 && remaining > 0) printf(" (necesitás apartar %s por mes)", money_str((int64_t)((__int128)remaining * 365 / (days > 30 ? days * 12 : 365)), g->currency));
            else if (remaining > 0) printf(" (ya pasó)");
            putchar('\n');
        }
    }
    free(list);
}

static void header(void)
{
    list_goals(0);
}
static void list_all(void)
{
    list_goals(1);
}

static void create(void)
{
    static const char *const priorities[] = {"Alta", "Media", "Baja"};
    Goal g = {0};
    char currency[8];
    int p;
    con_title("Nuevo objetivo (x cancela)");
    if (!ask_text("Producto", g.name, sizeof g.name, 1) || !ask_money("Precio estimado", &g.target) ||
            !ask_text("Moneda [ARS]", currency, sizeof currency, 0))
        return;
    for (char *c = currency; *c; c++) *c = (char)toupper((unsigned char)*c);
    if (!*currency) strcpy(currency, BASE_CURRENCY);
    if (!currency_valid(currency))
    {
        con_warn("La moneda son tres letras: ARS, USD, EUR.");
        return;
    }
    strcpy(g.currency, currency);
    if (!ask_choice("Prioridad", priorities, 3, 1, &p) || !ask_text("Categoría (opcional)", g.category, sizeof g.category, 0) ||
            !ask_date_optional("Fecha deseada dd/mm/aaaa (opcional)", g.desired_date))
        return;
    g.priority = p + 1;
    con_result(goal_create(&g), "Objetivo creado.");
}

static void edit(void)
{
    static const char *const priorities[] = {"Alta", "Media", "Baja"};
    Goal g;
    char text[96];
    Ymd date;
    int p;
    con_title("Editar objetivo (vacío = dejar igual)");
    if (!pick_goal("Objetivo", 0, &g) || !ask_text("Nuevo nombre", text, sizeof text, 0)) return;
    if (*text) strcpy(g.name, text);
    if (!ask_money_optional("Nuevo precio", &g.target) || !ask_choice("Prioridad", priorities, 3, g.priority - 1, &p) ||
            !ask_text("Nueva categoría", text, 48, 0))
        return;
    g.priority = p + 1;
    if (*text) strcpy(g.category, text);
    if (!ask_date_optional("Nueva fecha deseada", date)) return;
    if (*date) strcpy(g.desired_date, date);
    con_result(goal_edit(&g), "Objetivo actualizado.");
}

static void contribute(void)
{
    Goal g;
    Account from, to;
    int64_t amount;
    Iso when;
    con_title("Aportar a un objetivo");
    puts("  El dinero sigue siendo tuyo: solo queda apartado. Origen y destino pueden ser la misma cuenta.");
    if (pick_goal("Objetivo", 0, &g) && pick_account("Sale de", g.currency, &from) && pick_account("Queda en", g.currency, &to) &&
            ask_money("Importe", &amount) && ask_datetime(when))
        con_result(goal_contribute(g.id, from.id, to.id, amount, when), "Aporte registrado.");
}

static void withdraw(void)
{
    Goal g;
    Account from, to;
    int64_t amount;
    Iso when;
    con_title("Retirar de un objetivo");
    if (pick_goal("Objetivo", 0, &g) && pick_account("Sale de", g.currency, &from) && pick_account("Vuelve a", g.currency, &to) &&
            ask_money("Importe", &amount) && ask_datetime(when))
        con_result(goal_withdraw(g.id, from.id, to.id, amount, when), "Retiro registrado.");
}

static void show_check(int64_t base_price)
{
    static const char *const verdicts[] = {"Podés comprarlo sin tocar tus ahorros.", "Podés, pero usarías tu fondo de emergencia.",
                                           "Tendrías que usar ahorros o dinero apartado.", "No te alcanza."
                                          };
    PurchaseCheck c;
    if (purchase_check(base_price, &c))
    {
        con_error();
        return;
    }
    printf("  Patrimonio: %s → %s (la compra es el %s)\n", money_str(c.total, BASE_CURRENCY), money_str(c.total_after, BASE_CURRENCY), rate_str(c.of_total));
    printf("  Disponible: %s → %s (la compra es el %s)\n", money_str(c.available, BASE_CURRENCY), money_str(c.available_after, BASE_CURRENCY), rate_str(c.of_available));
    if (c.protected_fund) printf("  Fondo de emergencia dentro de lo disponible: %s\n", money_str(c.protected_fund, BASE_CURRENCY));
    printf("  Podés gastar sin perjudicar tus ahorros: %s\n", money_str(c.spendable, BASE_CURRENCY));
    if (c.recovery_days < 0) puts("  Con tu ahorro actual no se recupera ese dinero.");
    else printf("  Recuperarías ese dinero en unos %lld días ahorrando %s por mes%s.\n", (long long)c.recovery_days,
                    money_str(c.monthly_capacity, BASE_CURRENCY), c.capacity_months ? "" : " (solo hay datos del mes en curso)");
    if (c.verdict == BUY_OK) con_ok("%s", verdicts[c.verdict]);
    else con_warn("%s", verdicts[c.verdict]);
}

static void calculator(void)
{
    int64_t price;
    con_title("Calculadora de libertad de compra");
    if (ask_money("Precio en pesos", &price)) show_check(price);
}

static void simulate(void)
{
    Goal g;
    Iso now;
    int64_t base;
    int found;
    con_title("Simular la compra de un objetivo");
    if (!pick_goal("Objetivo", 0, &g)) return;
    iso_now(now);
    if (to_base(g.currency, g.target, now, &base, &found)) con_error();
    else if (!found) con_warn("Falta la cotización de %s.", g.currency);
    else show_check(base);
}

static void affordable(void)
{
    Goal *list;
    Iso now;
    int n, found;
    con_title("¿Qué puedo comprar sin perjudicar mis ahorros?");
    iso_now(now);
    if (goal_list(&list, &n, 0))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
    {
        PurchaseCheck c;
        int64_t base, pending = list[i].target - list[i].saved;
        printf("  ");
        con_cell(list[i].name, 30);
        /* Lo ya apartado para ese objetivo no sale de lo disponible. */
        if (pending <= 0)
        {
            printf("%ssí: ya tenés el dinero apartado%s\n", C_GREEN, C_RESET);
            continue;
        }
        if (to_base(list[i].currency, pending, now, &base, &found) || (found && purchase_check(base, &c)))
        {
            con_error();
            break;
        }
        if (!found) printf("falta la cotización de %s\n", list[i].currency);
        else printf("%s%s%s (faltan %s)\n", c.verdict == BUY_OK ? C_GREEN : C_YELLOW, c.verdict == BUY_OK ? "sí" : "todavía no",
                        C_RESET, money_str(pending, list[i].currency));
    }
    if (n == 0) puts("  Todavía no hay objetivos.");
    free(list);
}

static void buy(void)
{
    Goal g;
    Account a;
    int64_t price;
    Iso when;
    con_title("Marcar como comprado");
    if (!pick_goal("Objetivo", 0, &g)) return;
    price = g.target;
    printf("  Precio estimado: %s\n", money_str(g.target, g.currency));
    if (ask_money_optional("Precio real [el estimado]", &price) && pick_account("Cuenta que paga", g.currency, &a) &&
            ask_datetime(when) && ask_yes("¿Registrar la compra como gasto?"))
        con_result(goal_buy(g.id, a.id, price, when), "¡Comprado! Se registró el gasto.");
}

static void discard(void)
{
    Goal g;
    if (pick_goal("Objetivo", 0, &g) && ask_yes("¿Descartarlo? Lo apartado vuelve a quedar libre"))
        con_result(goal_discard(g.id), "Objetivo descartado.");
}

static void reopen(void)
{
    Goal g;
    if (pick_goal("Objetivo", 1, &g)) con_result(goal_reopen(g.id), "Objetivo reabierto.");
}

static void contributions(void)
{
    Goal g;
    Contribution *list;
    int n;
    if (!pick_goal("Objetivo", 1, &g)) return;
    if (contribution_list(g.id, &list, &n)) con_error();
    else for (int i = 0; i < n; i++)
            printf("  %s  %s en %s (movimiento %lld)%s\n", iso_human(list[i].datetime), money_str(list[i].amount, g.currency),
                   list[i].account, (long long)list[i].transaction_id, list[i].voided ? " ANULADO" : "");
    if (n == 0) puts("  Sin aportes.");
    free(list);
}

void goals_menu(void)
{
    static const MenuItem items[] = {{"Nuevo objetivo", create}, {"Aportar", contribute}, {"Retirar un aporte", withdraw},
        {"Ver aportes", contributions}, {"Simular la compra de un objetivo", simulate},
        {"Calculadora de libertad de compra", calculator}, {"¿Qué puedo comprar hoy?", affordable},
        {"Marcar como comprado", buy}, {"Editar objetivo", edit}, {"Descartar objetivo", discard},
        {"Reabrir objetivo descartado", reopen}, {"Ver todos, también los cerrados", list_all}
    };
    con_menu("Objetivos", items, 12, header, "Volver");
}
