#include "goals_repo.h"
#include "../database/db.h"
#include "../utils/util.h"
#include <stdlib.h>

#define COLS "SELECT g.id,g.target_amount,(SELECT coalesce(sum(c.amount),0) FROM goal_contributions c " \
             "JOIN transactions t ON t.id=c.transaction_id WHERE c.goal_id=g.id AND t.voided_at IS NULL)," \
             "g.name,g.currency,g.category,g.status,g.priority,g.desired_date,g.created_at,g.closed_at FROM goals g "

typedef struct
{
    Goal *v;
    int n;
} List;

static int row(sqlite3_stmt *st, void *ctx)
{
    List *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Goal *g = &l->v[l->n++];
    g->id = sqlite3_column_int64(st, 0);
    g->target = sqlite3_column_int64(st, 1);
    g->saved = sqlite3_column_int64(st, 2);
    db_col(st, 3, g->name, sizeof g->name);
    db_col(st, 4, g->currency, sizeof g->currency);
    db_col(st, 5, g->category, sizeof g->category);
    db_col(st, 6, g->status, sizeof g->status);
    g->priority = sqlite3_column_int(st, 7);
    db_col(st, 8, g->desired_date, sizeof g->desired_date);
    db_col(st, 9, g->created_at, sizeof g->created_at);
    db_col(st, 10, g->closed_at, sizeof g->closed_at);
    return 0;
}

int goal_list(Goal **out, int *n, int include_closed)
{
    List l = {0};
    int rc = db_each(row, &l,
                     COLS "WHERE ?1 OR g.status IN('quiero','ahorrando','listo') ORDER BY g.status IN('comprado','descartado'),"
                     "g.priority,coalesce(nullif(g.desired_date,''),'9999'),g.id", "i", include_closed);
    *out = l.v;
    *n = l.n;
    return rc;
}

int goal_get(int64_t id, Goal *out)
{
    List l = {0};
    int rc = db_each(row, &l, COLS "WHERE g.id=?1", "l", id);
    if (rc == 0 && l.n == 0) rc = fail("El objetivo no existe.");
    if (rc == 0) *out = l.v[0];
    free(l.v);
    return rc;
}

int goal_insert(const Goal *g, int64_t *id)
{
    if (db_run("INSERT INTO goals(name,target_amount,currency,priority,category,desired_date,status,created_at)"
               " VALUES(?,?,?,?,?,nullif(?,''),?,?)",
               "slsissss", g->name, g->target, g->currency, g->priority, g->category, g->desired_date, g->status,
               g->created_at))
        return -1;
    *id = db_last_id();
    return 0;
}

int goal_update(const Goal *g)
{
    return db_run("UPDATE goals SET name=?,target_amount=?,priority=?,category=?,desired_date=nullif(?,''),status=?,"
                  "closed_at=nullif(?,'') WHERE id=?",
                  "slissssl", g->name, g->target, g->priority, g->category, g->desired_date, g->status, g->closed_at, g->id);
}

int contribution_insert(int64_t goal_id, int64_t amount, const char *iso, int64_t tx_id)
{
    return db_run("INSERT INTO goal_contributions(goal_id,amount,datetime,transaction_id) VALUES(?,?,?,?)", "llsl",
                  goal_id, amount, iso, tx_id);
}

typedef struct
{
    Contribution *v;
    int n;
} ContributionList;

static int contribution_row(sqlite3_stmt *st, void *ctx)
{
    ContributionList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Contribution *c = &l->v[l->n++];
    c->amount = sqlite3_column_int64(st, 0);
    c->transaction_id = sqlite3_column_int64(st, 1);
    db_col(st, 2, c->datetime, sizeof c->datetime);
    db_col(st, 3, c->account, sizeof c->account);
    c->voided = sqlite3_column_int(st, 4);
    return 0;
}

int contribution_list(int64_t goal_id, Contribution **out, int *n)
{
    ContributionList l = {0};
    int rc = db_each(contribution_row, &l,
                     "SELECT c.amount,c.transaction_id,c.datetime,a.name,t.voided_at IS NOT NULL FROM goal_contributions c"
                     " JOIN transactions t ON t.id=c.transaction_id JOIN accounts a ON a.id=t.account_id"
                     " WHERE c.goal_id=? ORDER BY unixepoch(c.datetime),c.id", "l", goal_id);
    *out = l.v;
    *n = l.n;
    return rc;
}

int contribution_goal_of(int64_t transfer_id, int64_t *goal_id, int64_t *account_id)
{
#define FIND "FROM goal_contributions c JOIN transactions t ON t.id=c.transaction_id WHERE t.transfer_id=?"
    return db_i64(goal_id, "SELECT c.goal_id " FIND, "l", transfer_id) ||
           db_i64(account_id, "SELECT t.account_id " FIND, "l", transfer_id)
           ? -1 : 0;
}
