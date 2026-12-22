#include "tx_repo.h"
#include "../database/db.h"
#include "../utils/util.h"
#include <stdlib.h>

#define COLS "SELECT t.id,t.account_id,t.amount,t.transfer_id,t.goal_id,t.corrects_id,a.name,a.currency,t.type," \
             "t.datetime,t.created_at,t.voided_at,t.description,t.category,t.notes,t.void_reason,d.period,d.employer " \
             "FROM transactions t JOIN accounts a ON a.id=t.account_id " \
             "LEFT JOIN income_details d ON d.transaction_id=t.id "

typedef struct
{
    Tx *v;
    int n;
} List;

static int row(sqlite3_stmt *st, void *ctx)
{
    List *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Tx *t = &l->v[l->n++];
    t->id = sqlite3_column_int64(st, 0);
    t->account_id = sqlite3_column_int64(st, 1);
    t->amount = sqlite3_column_int64(st, 2);
    t->transfer_id = sqlite3_column_int64(st, 3);
    t->goal_id = sqlite3_column_int64(st, 4);
    t->corrects_id = sqlite3_column_int64(st, 5);
    db_col(st, 6, t->account, sizeof t->account);
    db_col(st, 7, t->currency, sizeof t->currency);
    db_col(st, 8, t->type, sizeof t->type);
    db_col(st, 9, t->datetime, sizeof t->datetime);
    db_col(st, 10, t->created_at, sizeof t->created_at);
    db_col(st, 11, t->voided_at, sizeof t->voided_at);
    db_col(st, 12, t->description, sizeof t->description);
    db_col(st, 13, t->category, sizeof t->category);
    db_col(st, 14, t->notes, sizeof t->notes);
    db_col(st, 15, t->void_reason, sizeof t->void_reason);
    db_col(st, 16, t->period, sizeof t->period);
    db_col(st, 17, t->employer, sizeof t->employer);
    return 0;
}

int tx_list(const TxFilter *f, Tx **out, int *n)
{
    List l = {0};
    int rc = db_each(row, &l,
                     COLS "WHERE (?1=0 OR t.account_id=?1) AND (?2=0 OR t.goal_id=?2) AND (?3=0 OR t.transfer_id=?3)"
                     " AND (?4 IS NULL OR t.type=?4) AND (?5 IS NULL OR substr(t.datetime,1,7)=?5)"
                     " AND (?6 IS NULL OR substr(t.datetime,1,10)>=?6) AND (?7 IS NULL OR substr(t.datetime,1,10)<=?7)"
                     " AND (?8 OR t.voided_at IS NULL) ORDER BY unixepoch(t.datetime) DESC,t.id DESC LIMIT ?9",
                     "lllssssii", f->account_id, f->goal_id, f->transfer_id, f->type, f->month, f->from, f->to,
                     f->include_voided, f->limit ? f->limit : -1);
    *out = l.v;
    *n = l.n;
    return rc;
}

int tx_get(int64_t id, Tx *out)
{
    List l = {0};
    int rc = db_each(row, &l, COLS "WHERE t.id=?1", "l", id);
    if (rc == 0 && l.n == 0) rc = fail("El movimiento no existe.");
    if (rc == 0) *out = l.v[0];
    free(l.v);
    return rc;
}

int tx_insert(Tx *t)
{
    iso_now(t->created_at);
    if (db_run("INSERT INTO transactions(account_id,type,amount,datetime,description,category,notes,transfer_id,"
               "goal_id,corrects_id,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
               "lslssssLLLs", t->account_id, t->type, t->amount, t->datetime, t->description, t->category, t->notes,
               t->transfer_id, t->goal_id, t->corrects_id, t->created_at))
        return -1;
    t->id = db_last_id();
    return 0;
}

int income_detail_insert(const Tx *t)
{
    return db_run("INSERT INTO income_details(transaction_id,category,period,employer) VALUES(?,?,?,?)", "lsss",
                  t->id, t->category, t->period, t->employer);
}

int tx_mark_void(int64_t id, const char *when, const char *reason)
{
    return db_run("UPDATE transactions SET voided_at=?,void_reason=? WHERE id=?", "ssl", when, reason, id);
}

int tx_next_transfer(int64_t *out)
{
    return db_i64(out, "SELECT coalesce(max(transfer_id),0)+1 FROM transactions", "");
}

int tx_first_date(Ymd out)
{
    return db_text(out, sizeof(Ymd),
                   "SELECT min(d) FROM (SELECT min(substr(created_at,1,10)) d FROM accounts"
                   " UNION ALL SELECT min(substr(datetime,1,10)) FROM transactions WHERE voided_at IS NULL)", "");
}

int tx_interest_total(int64_t account_id, const char *month, int64_t *out)
{
    return db_i64(out,
                  "SELECT coalesce(sum(amount),0) FROM transactions WHERE type='interes' AND voided_at IS NULL"
                  " AND account_id=?1 AND (?2 IS NULL OR substr(datetime,1,7)=?2)",
                  "ls", account_id, month);
}

int tx_last_interest(int64_t account_id, Iso out)
{
    return db_text(out, sizeof(Iso),
                   "SELECT datetime FROM transactions WHERE type='interes' AND voided_at IS NULL AND account_id=?"
                   " ORDER BY unixepoch(datetime) DESC LIMIT 1", "l", account_id);
}

int tx_goal_expenses(int64_t goal_id, int64_t *count)
{
    return db_i64(count, "SELECT count(*) FROM transactions WHERE goal_id=? AND type='gasto' AND voided_at IS NULL", "l", goal_id);
}
