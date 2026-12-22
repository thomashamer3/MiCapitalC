#include "tx_service.h"
#include "../database/db.h"
#include "../repositories/accounts_repo.h"
#include "../repositories/goals_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "goals_service.h"
#include <stdlib.h>
#include <string.h>

static int check_movement(int64_t account_id, const char *iso, int64_t amount)
{
    Account a;
    Iso now;
    int64_t when, opened, present;
    if (amount == 0 || amount > MONEY_MAX || amount < -MONEY_MAX) return fail("El importe no es válido.");
    iso_now(now);
    if (account_get(account_id, &a) || iso_epoch(iso, &when) || iso_epoch(a.created_at, &opened) || iso_epoch(now, &present))
        return -1;
    if (a.archived) return fail("La cuenta '%s' está archivada.", a.name);
    if (when > present) return fail("No se registran movimientos futuros como si fueran reales.");
    if (when < opened)
        return fail("La cuenta '%s' empieza el %s. Cambiá su fecha de apertura si hace falta.", a.name, iso_human(a.created_at));
    return 0;
}

int tx_insert_checked(Tx *t)
{
    if (check_movement(t->account_id, t->datetime, t->amount) || tx_insert(t)) return -1;
    return strcmp(t->type, "ingreso") == 0 ? income_detail_insert(t) : 0;
}

int tx_add(Tx *t)
{
    if (strcmp(t->type, "ingreso") && strcmp(t->type, "gasto") && strcmp(t->type, "interes") && strcmp(t->type, "ajuste"))
        return fail("Tipo de movimiento no válido.");
    if (!strcmp(t->type, "gasto")) t->amount = -t->amount;
    return db_begin() ? -1 : db_end(tx_insert_checked(t));
}

int adjust_to(int64_t account_id, int64_t real_balance, const char *reason)
{
    Tx t = {.account_id = account_id};
    int64_t balance;
    if (account_balance(account_id, INT64_MAX, &balance)) return -1;
    t.amount = real_balance - balance;
    if (t.amount == 0) return fail("El saldo ya coincide: no hace falta ajustar.");
    strcpy(t.type, "ajuste");
    iso_now(t.datetime);
    str_copy(t.description, sizeof t.description, reason);
    return tx_add(&t);
}

int transfer_legs(int64_t from, int64_t to, int64_t out, int64_t in, const char *iso, const char *description,
                  const char *type, int64_t goal_id, int64_t *out_id, int64_t *in_id)
{
    Tx t = {.goal_id = goal_id};
    str_copy(t.type, sizeof t.type, type);
    str_copy(t.datetime, sizeof t.datetime, iso);
    str_copy(t.description, sizeof t.description, description);
    if (tx_next_transfer(&t.transfer_id)) return -1;
    t.account_id = from;
    t.amount = -out;
    if (tx_insert_checked(&t)) return -1;
    *out_id = t.id;
    t.account_id = to;
    t.amount = in;
    if (tx_insert_checked(&t)) return -1;
    *in_id = t.id;
    return 0;
}

int transfer_add(int64_t from, int64_t to, int64_t out, int64_t in, const char *iso, const char *description)
{
    Account a, b;
    int64_t x, y;
    if (from == to) return fail("Elegí dos cuentas distintas.");
    if (out <= 0 || in <= 0) return fail("El importe debe ser mayor que cero.");
    if (account_get(from, &a) || account_get(to, &b)) return -1;
    if (!strcmp(a.currency, b.currency) && out != in) return fail("Con la misma moneda, sale y entra el mismo importe.");
    const char *type = a.available == b.available ? "transferencia" : b.available ? "retiro" : "aporte";
    return db_begin() ? -1 : db_end(transfer_legs(from, to, out, in, iso, description, type, 0, &x, &y));
}

/* Los aportes vigentes de un objetivo nunca pueden quedar negativos. */
static int check_goal_after_void(int64_t goal_id, int64_t account_id)
{
    int64_t reserved;
    if (account_id)
    {
        if (account_reserved_for(account_id, goal_id, &reserved)) return -1;
        if (reserved < 0) return fail("Ese dinero ya se retiró del objetivo: anulá primero el retiro.");
    }
    return goal_refresh(goal_id, 1);
}

static int void_inside(const Tx *t, const char *reason)
{
    Iso now;
    Tx *legs = NULL;
    int n = 0, rc;
    int64_t goal = t->goal_id, account = 0;
    iso_now(now);
    if (!t->transfer_id)
    {
        rc = tx_mark_void(t->id, now, reason);
    }
    else
    {
        rc = tx_list(&(TxFilter)
        {
            .transfer_id = t->transfer_id
        }, &legs, &n) ||
        contribution_goal_of(t->transfer_id, &goal, &account) ? -1 : 0;
        for (int i = 0; rc == 0 && i < n; i++) rc = tx_mark_void(legs[i].id, now, reason);
        free(legs);
    }
    if (rc == 0 && goal) rc = check_goal_after_void(goal, account);
    return rc;
}

int tx_void(int64_t id, const char *reason)
{
    Tx t;
    if (!*reason) return fail("Escribí el motivo de la anulación.");
    if (tx_get(id, &t)) return -1;
    if (*t.voided_at) return fail("El movimiento ya está anulado.");
    return db_begin() ? -1 : db_end(void_inside(&t, reason));
}

static int correct_inside(const Tx *old, Tx *fixed, const char *reason)
{
    Iso now;
    iso_now(now);
    /* La corrección conserva el vínculo con el objetivo, así que no hay que revisarlo. */
    return tx_mark_void(old->id, now, reason) ? -1 : tx_insert_checked(fixed);
}

int tx_correct(int64_t id, Tx *fixed, const char *reason)
{
    Tx old;
    if (!*reason) return fail("Escribí el motivo de la corrección.");
    if (tx_get(id, &old)) return -1;
    if (*old.voided_at) return fail("El movimiento ya está anulado.");
    if (old.transfer_id) return fail("Una transferencia o aporte se anula y se vuelve a cargar.");
    if ((!strcmp(old.type, "ingreso") && fixed->amount <= 0) || (!strcmp(old.type, "gasto") && fixed->amount >= 0))
        return fail("El importe no corresponde a ese tipo de movimiento.");
    str_copy(fixed->type, sizeof fixed->type, old.type);
    fixed->transfer_id = 0;
    fixed->goal_id = old.goal_id;
    fixed->corrects_id = id;
    return db_begin() ? -1 : db_end(correct_inside(&old, fixed, reason));
}
