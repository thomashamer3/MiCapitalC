#include "modules.h"
#include "../services/account_service.h"
#include "../services/goals_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>

int pick_account(const char *label, const char *currency, Account *out)
{
    Portfolio p;
    int shown[256], n = 0, choice, ok = 0;
    if (portfolio_load(&p, NULL))
    {
        con_error();
        return 0;
    }
    for (int i = 0; i < p.n && n < 256; i++)
    {
        AccountStatus *s = &p.items[i];
        if (s->account.archived || (currency && strcmp(currency, s->account.currency))) continue;
        shown[n++] = i;
        printf("   %2d. ", n);
        con_cell(s->account.name, 24);
        printf("%s\n", money_str(s->balance, s->account.currency));
    }
    if (n == 0) con_warn(currency ? "No tenés cuentas en %s. Creala en Cuentas y ahorros." : "Primero creá una cuenta en Cuentas y ahorros.%s",
                             currency ? currency : "");
    else if (ask_int(label, 1, n, n == 1 ? 1 : 0, &choice))
    {
        *out = p.items[shown[choice - 1]].account;
        ok = 1;
    }
    portfolio_free(&p);
    return ok;
}

int pick_goal(const char *label, int include_closed, Goal *out)
{
    Goal *list;
    int n, choice, ok = 0;
    if (goal_list(&list, &n, include_closed))
    {
        con_error();
        return 0;
    }
    for (int i = 0; i < n; i++)
    {
        printf("   %2d. ", i + 1);
        con_cell(list[i].name, 30);
        printf("%s de %s · %s\n", money_str(list[i].saved, list[i].currency), money_str(list[i].target, list[i].currency),
               goal_status_label(list[i].status));
    }
    if (n == 0) con_warn("Todavía no hay objetivos.");
    else if (ask_int(label, 1, n, n == 1 ? 1 : 0, &choice))
    {
        *out = list[choice - 1];
        ok = 1;
    }
    free(list);
    return ok;
}

int pick_movement(Tx *out)
{
    int id;
    if (!ask_int("Número de movimiento", 1, 2000000000, -1, &id)) return 0;
    if (tx_get(id, out))
    {
        con_error();
        return 0;
    }
    print_movements(out, 1);
    return 1;
}

const char *type_label(const char *t)
{
    return !strcmp(t, "ingreso") ? "Ingreso" : !strcmp(t, "gasto") ? "Gasto" : !strcmp(t, "transferencia") ? "Transferencia"
           : !strcmp(t, "aporte") ? "Aporte a ahorro" : !strcmp(t, "retiro") ? "Retiro" : !strcmp(t, "interes") ? "Interés" : "Ajuste";
}

void print_movements(const Tx *list, int n)
{
    if (n == 0)
    {
        puts("  Sin movimientos.");
        return;
    }
    printf("%s  ", C_DIM);
    con_cell("N.º", -5);
    con_cell("Fecha y hora", 16);
    con_cell("Cuenta", 16);
    con_cell("Tipo", 15);
    con_cell("Importe", -20);
    printf("Concepto%s\n", C_RESET);
    for (int i = 0; i < n; i++)
    {
        const Tx *t = &list[i];
        char id[24];
        snprintf(id, sizeof id, "%lld", (long long)t->id);
        printf("  ");
        con_cell(id, -5);
        con_cell(iso_human(t->datetime), 16);
        con_cell(t->account, 16);
        con_cell(type_label(t->type), 15);
        printf("%s", *t->voided_at ? C_DIM : t->amount < 0 ? C_RED : C_GREEN);
        con_cell(money_str(t->amount, t->currency), -20);
        printf("%s%s", C_RESET, t->description);
        if (*t->category) printf(" [%s]", t->category);
        if (*t->period) printf(" período %s", t->period);
        if (*t->employer) printf(" · %s", t->employer);
        if (*t->notes) printf(" — %s", t->notes);
        if (t->corrects_id) printf(" (corrige el %lld)", (long long)t->corrects_id);
        if (*t->voided_at) printf(" ANULADO el %s: %s", iso_human(t->voided_at), t->void_reason);
        putchar('\n');
    }
}

int confirm_spending(const Account *a, int64_t amount)
{
    int64_t balance, free_money;
    if (account_balance(a->id, INT64_MAX, &balance) || account_free_balance(a->id, 0, &free_money))
    {
        con_error();
        return 0;
    }
    if (amount > balance) con_warn("La cuenta tiene %s: va a quedar en negativo.", money_str(balance, a->currency));
    else if (amount > free_money) con_warn("Vas a usar dinero apartado para objetivos (libre: %s).", money_str(free_money, a->currency));
    else return 1;
    return ask_yes("¿Seguir igual?");
}

void warn_missing_rates(int missing)
{
    if (missing) con_warn("%d cuenta(s) o movimiento(s) en otra moneda no se suman: falta su cotización (menú Cotizaciones).", missing);
}
