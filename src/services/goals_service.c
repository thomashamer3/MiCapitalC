#include "goals_service.h"
#include "../database/db.h"
#include "../repositories/accounts_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "account_service.h"
#include "tx_service.h"
#include <string.h>

int goal_is_open(const Goal *g)
{
    return strcmp(g->status, "comprado") && strcmp(g->status, "descartado");
}

const char *goal_status_label(const char *s)
{
    return !strcmp(s, "quiero") ? "Quiero comprarlo" : !strcmp(s, "ahorrando") ? "Estoy ahorrando"
           : !strcmp(s, "listo") ? "Ya tengo el dinero" : !strcmp(s, "comprado") ? "Comprado" : "Descartado";
}

const char *priority_label(int p)
{
    return p == 1 ? "Alta" : p == 2 ? "Media" : "Baja";
}

static const char *status_for(const Goal *g)
{
    return g->saved >= g->target ? "listo" : g->saved > 0 ? "ahorrando" : "quiero";
}

int goal_create(Goal *g)
{
    if (!*g->name) return fail("El objetivo necesita un nombre.");
    if (!currency_valid(g->currency)) return fail("La moneda son tres letras mayúsculas: ARS, USD, EUR.");
    if (g->target <= 0) return fail("El precio debe ser mayor que cero.");
    strcpy(g->status, "quiero");
    iso_now(g->created_at);
    return goal_insert(g, &g->id);
}

int goal_edit(const Goal *g)
{
    if (g->target <= 0) return fail("El precio debe ser mayor que cero.");
    return goal_update(g) || goal_refresh(g->id, 0) ? -1 : 0;
}

int goal_refresh(int64_t goal_id, int reopen)
{
    Goal g;
    int64_t purchases;
    if (goal_get(goal_id, &g)) return -1;
    if (!goal_is_open(&g))
    {
        if (!reopen || strcmp(g.status, "comprado")) return 0;
        if (tx_goal_expenses(goal_id, &purchases)) return -1;
        if (purchases) return 0; /* sigue comprado */
    }
    g.closed_at[0] = '\0';
    strcpy(g.status, status_for(&g));
    return goal_update(&g);
}

static int check_accounts(const Goal *g, int64_t from, int64_t to, int64_t amount)
{
    Account a, b;
    if (!goal_is_open(g)) return fail("El objetivo está cerrado.");
    if (amount <= 0) return fail("El importe debe ser mayor que cero.");
    if (account_get(from, &a) || account_get(to, &b)) return -1;
    if (strcmp(a.currency, g->currency) || strcmp(b.currency, g->currency))
        return fail("Las cuentas deben estar en la moneda del objetivo (%s).", g->currency);
    return 0;
}

/* sign > 0: aporte (el dinero queda en `to`); sign < 0: retiro (sale de `from`). */
static int move_inside(const Goal *g, int64_t from, int64_t to, int64_t amount, const char *iso, int sign)
{
    int64_t out_id, in_id;
    char name[96], text[160];
    str_copy(name, sizeof name, g->name);
    snprintf(text, sizeof text, "%s: %s", sign > 0 ? "Aporte al objetivo" : "Retiro del objetivo", name);
    if (transfer_legs(from, to, amount, amount, iso, text, sign > 0 ? "aporte" : "retiro", g->id, &out_id, &in_id) ||
            contribution_insert(g->id, sign * amount, iso, sign > 0 ? in_id : out_id))
        return -1;
    return goal_refresh(g->id, 0);
}

int goal_contribute(int64_t goal_id, int64_t from, int64_t to, int64_t amount, const char *iso)
{
    Goal g;
    int64_t free_money;
    if (goal_get(goal_id, &g) || check_accounts(&g, from, to, amount) || account_free_balance(from, 0, &free_money)) return -1;
    if (amount > free_money) return fail("En esa cuenta hay %s sin apartar.", money_str(free_money, g.currency));
    return db_begin() ? -1 : db_end(move_inside(&g, from, to, amount, iso, 1));
}

int goal_withdraw(int64_t goal_id, int64_t from, int64_t to, int64_t amount, const char *iso)
{
    Goal g;
    int64_t reserved;
    if (goal_get(goal_id, &g) || check_accounts(&g, from, to, amount) || account_reserved_for(from, goal_id, &reserved)) return -1;
    if (amount > reserved) return fail("En esa cuenta hay %s apartados para este objetivo.", money_str(reserved, g.currency));
    return db_begin() ? -1 : db_end(move_inside(&g, from, to, amount, iso, -1));
}

static int buy_inside(Goal *g, int64_t account_id, int64_t price, const char *iso)
{
    Tx t = {.account_id = account_id, .amount = -price, .goal_id = g->id};
    strcpy(t.type, "gasto");
    str_copy(t.datetime, sizeof t.datetime, iso);
    snprintf(t.description, sizeof t.description, "Compra: %s", g->name);
    str_copy(t.category, sizeof t.category, *g->category ? g->category : "Compras");
    if (tx_insert_checked(&t)) return -1;
    strcpy(g->status, "comprado");
    str_copy(g->closed_at, sizeof g->closed_at, iso);
    return goal_update(g);
}

int goal_buy(int64_t goal_id, int64_t account_id, int64_t price, const char *iso)
{
    Goal g;
    int64_t balance;
    if (goal_get(goal_id, &g) || check_accounts(&g, account_id, account_id, price) ||
            account_free_balance(account_id, goal_id, &balance))
        return -1;
    if (price > balance)
        return fail("En esa cuenta podés usar %s. Pasá dinero de otra cuenta antes de comprar.", money_str(balance, g.currency));
    return db_begin() ? -1 : db_end(buy_inside(&g, account_id, price, iso));
}

int goal_discard(int64_t goal_id)
{
    Goal g;
    if (goal_get(goal_id, &g)) return -1;
    if (!goal_is_open(&g)) return fail("El objetivo ya está cerrado.");
    strcpy(g.status, "descartado");
    iso_now(g.closed_at);
    return goal_update(&g);
}

int goal_reopen(int64_t goal_id)
{
    Goal g;
    if (goal_get(goal_id, &g)) return -1;
    if (strcmp(g.status, "descartado")) return fail("Solo se reabren objetivos descartados. Una compra se revierte anulando su gasto.");
    strcpy(g.status, "quiero");
    g.closed_at[0] = '\0';
    return goal_update(&g) || goal_refresh(goal_id, 0) ? -1 : 0;
}

int64_t goal_days_left(int64_t remaining, int64_t monthly)
{
    if (remaining <= 0) return 0;
    if (monthly <= 0) return -1;
    return (int64_t)(((__int128)remaining * 365 + (__int128)monthly * 12 - 1) / ((__int128)monthly * 12));
}
