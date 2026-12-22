#include "accounts_repo.h"
#include "../database/db.h"
#include "../utils/util.h"
#include <stdlib.h>

#define COLS "SELECT id,initial_balance,name,type,currency,available,archived,created_at FROM accounts "

typedef struct
{
    Account *v;
    int n;
} List;

static int row(sqlite3_stmt *st, void *ctx)
{
    List *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Account *a = &l->v[l->n++];
    a->id = sqlite3_column_int64(st, 0);
    a->initial_balance = sqlite3_column_int64(st, 1);
    db_col(st, 2, a->name, sizeof a->name);
    db_col(st, 3, a->type, sizeof a->type);
    db_col(st, 4, a->currency, sizeof a->currency);
    a->available = sqlite3_column_int(st, 5);
    a->archived = sqlite3_column_int(st, 6);
    db_col(st, 7, a->created_at, sizeof a->created_at);
    return 0;
}

int account_list(Account **out, int *n, int include_archived)
{
    List l = {0};
    int rc = db_each(row, &l, COLS "WHERE archived=0 OR ?1 ORDER BY archived,id", "i", include_archived);
    *out = l.v;
    *n = l.n;
    return rc;
}

int account_get(int64_t id, Account *out)
{
    List l = {0};
    int rc = db_each(row, &l, COLS "WHERE id=?1", "l", id);
    if (rc == 0 && l.n == 0) rc = fail("La cuenta no existe.");
    if (rc == 0) *out = l.v[0];
    free(l.v);
    return rc;
}

int account_insert(const Account *a, int64_t *id)
{
    if (db_run("INSERT INTO accounts(name,type,currency,initial_balance,available,created_at) VALUES(?,?,?,?,?,?)",
               "ssslis", a->name, a->type, a->currency, a->initial_balance,
               a->available, a->created_at))
        return -1;
    *id = db_last_id();
    return 0;
}

int account_update(const Account *a)
{
    return db_run("UPDATE accounts SET name=?,type=?,available=?,created_at=?,archived=? WHERE id=?", "ssisil",
                  a->name, a->type, a->available, a->created_at, a->archived, a->id);
}

int account_balance(int64_t id, int64_t until_epoch, int64_t *out)
{
    return db_i64(out,
                  "SELECT CASE WHEN unixepoch(a.created_at)<=?2 THEN a.initial_balance ELSE 0 END+"
                  "(SELECT coalesce(sum(amount),0) FROM transactions t WHERE t.account_id=a.id"
                  " AND t.voided_at IS NULL AND unixepoch(t.datetime)<=?2) FROM accounts a WHERE a.id=?1",
                  "ll", id, until_epoch);
}

int account_first_movement(int64_t id, int64_t *epoch)
{
    return db_i64(epoch, "SELECT coalesce(min(unixepoch(datetime)),0) FROM transactions WHERE account_id=? AND voided_at IS NULL",
                  "l", id);
}

#define RESERVED "SELECT coalesce(sum(c.amount),0) FROM goal_contributions c JOIN transactions t ON t.id=c.transaction_id " \
                 "JOIN goals g ON g.id=c.goal_id WHERE t.voided_at IS NULL AND t.account_id=?1 "

int account_reserved(int64_t id, int64_t except_goal, int64_t *out)
{
    return db_i64(out, RESERVED "AND g.status IN('quiero','ahorrando','listo') AND g.id<>?2", "ll", id, except_goal);
}

int account_reserved_for(int64_t id, int64_t goal, int64_t *out)
{
    return db_i64(out, RESERVED "AND g.id=?2", "ll", id, goal);
}
