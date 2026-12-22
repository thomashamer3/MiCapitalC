#include "misc_repo.h"
#include "../database/db.h"
#include "../utils/util.h"
#include <stdlib.h>

/* --- Fotografías de saldo --- */
typedef struct
{
    Snapshot *v;
    int n;
} SnapshotList;

static int snapshot_row(sqlite3_stmt *st, void *ctx)
{
    SnapshotList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Snapshot *s = &l->v[l->n++];
    s->account_id = sqlite3_column_int64(st, 0);
    s->balance = sqlite3_column_int64(st, 1);
    db_col(st, 2, s->account, sizeof s->account);
    db_col(st, 3, s->currency, sizeof s->currency);
    db_col(st, 4, s->datetime, sizeof s->datetime);
    return 0;
}

int snapshot_add(int64_t account_id, int64_t balance, const char *iso)
{
    return db_run("INSERT INTO balance_snapshots(account_id,balance,datetime) VALUES(?,?,?)", "lls", account_id, balance, iso);
}

int snapshot_exists_on(const char *ymd, int *exists)
{
    int64_t v;
    int rc = db_i64(&v, "SELECT count(*) FROM balance_snapshots WHERE substr(datetime,1,10)=?", "s", ymd);
    *exists = v > 0;
    return rc;
}

int snapshot_list(int limit, Snapshot **out, int *n)
{
    SnapshotList l = {0};
    int rc = db_each(snapshot_row, &l,
                     "SELECT s.account_id,s.balance,a.name,a.currency,s.datetime FROM balance_snapshots s"
                     " JOIN accounts a ON a.id=s.account_id ORDER BY s.id DESC LIMIT ?", "i", limit);
    *out = l.v;
    *n = l.n;
    return rc;
}

/* --- Recordatorios --- */
typedef struct
{
    Reminder *v;
    int n;
} ReminderList;

static int reminder_row(sqlite3_stmt *st, void *ctx)
{
    ReminderList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    Reminder *r = &l->v[l->n++];
    r->id = sqlite3_column_int64(st, 0);
    r->amount = sqlite3_column_int64(st, 1);
    db_col(st, 2, r->title, sizeof r->title);
    db_col(st, 3, r->kind, sizeof r->kind);
    db_col(st, 4, r->recurrence, sizeof r->recurrence);
    db_col(st, 5, r->due_date, sizeof r->due_date);
    r->anchor_day = sqlite3_column_int(st, 6);
    db_col(st, 7, r->done_at, sizeof r->done_at);
    return 0;
}

#define REMINDER_COLS "SELECT id,amount,title,kind,recurrence,due_date,anchor_day,done_at FROM reminders "

int reminder_insert(const Reminder *r)
{
    Iso now;
    iso_now(now);
    return db_run("INSERT INTO reminders(title,kind,due_date,amount,recurrence,anchor_day,created_at) VALUES(?,?,?,?,?,?,?)",
                  "sssLsis", r->title, r->kind, r->due_date, r->amount, r->recurrence, r->anchor_day, now);
}

int reminder_list(const char *from, const char *to, Reminder **out, int *n)
{
    ReminderList l = {0};
    int rc = db_each(reminder_row, &l, REMINDER_COLS "WHERE done_at IS NULL AND due_date BETWEEN ? AND ? ORDER BY due_date,id", "ss", from, to);
    *out = l.v;
    *n = l.n;
    return rc;
}

int reminder_get(int64_t id, Reminder *out)
{
    ReminderList l = {0};
    int rc = db_each(reminder_row, &l, REMINDER_COLS "WHERE id=? AND done_at IS NULL", "l", id);
    if (rc == 0 && l.n == 0) rc = fail("El recordatorio no existe o ya está terminado.");
    if (rc == 0) *out = l.v[0];
    free(l.v);
    return rc;
}

int reminder_set(int64_t id, const char *due_date, const char *done_at)
{
    return db_run("UPDATE reminders SET due_date=?,done_at=? WHERE id=?", "ssl", due_date, done_at, id);
}

/* --- Diario --- */
typedef struct
{
    JournalEntry *v;
    int n;
} JournalList;

static int journal_row(sqlite3_stmt *st, void *ctx)
{
    JournalList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    JournalEntry *e = &l->v[l->n++];
    e->id = sqlite3_column_int64(st, 0);
    e->goal_id = sqlite3_column_int64(st, 1);
    e->transaction_id = sqlite3_column_int64(st, 2);
    db_col(st, 3, e->datetime, sizeof e->datetime);
    db_col(st, 4, e->topic, sizeof e->topic);
    db_col(st, 5, e->text, sizeof e->text);
    return 0;
}

int journal_insert(const JournalEntry *e)
{
    return db_run("INSERT INTO journal(datetime,topic,text,goal_id,transaction_id) VALUES(?,?,?,?,?)", "sssLL",
                  e->datetime, e->topic, e->text, e->goal_id, e->transaction_id);
}

int journal_list(const char *search, int limit, JournalEntry **out, int *n)
{
    JournalList l = {0};
    int rc = db_each(journal_row, &l,
                     "SELECT id,goal_id,transaction_id,datetime,topic,text FROM journal"
                     " WHERE ?1='' OR instr(lower(text||' '||topic),lower(?1)) ORDER BY id DESC LIMIT ?2", "si", search, limit);
    *out = l.v;
    *n = l.n;
    return rc;
}

/* --- Preferencias --- */
int setting_get(const char *key, const char *dflt, char *out, size_t size)
{
    return db_text(out, size, "SELECT coalesce((SELECT value FROM settings WHERE key=?),?)", "ss", key, dflt);
}

int setting_set(const char *key, const char *value)
{
    return db_run("INSERT INTO settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value", "ss", key, value);
}

/* --- Historial de copias --- */
typedef struct
{
    BackupEntry *v;
    int n;
} BackupList;

static int backup_row(sqlite3_stmt *st, void *ctx)
{
    BackupList *l = ctx;
    l->v = list_grow(l->v, l->n, sizeof *l->v);
    BackupEntry *b = &l->v[l->n++];
    b->size = sqlite3_column_int64(st, 0);
    db_col(st, 1, b->path, sizeof b->path);
    db_col(st, 2, b->kind, sizeof b->kind);
    db_col(st, 3, b->datetime, sizeof b->datetime);
    return 0;
}

int backup_log(const BackupEntry *b)
{
    return db_run("INSERT OR IGNORE INTO backups(path,datetime,kind,size) VALUES(?,?,?,?)", "sssl", b->path, b->datetime, b->kind, b->size);
}

int backup_list(BackupEntry **out, int *n)
{
    BackupList l = {0};
    int rc = db_each(backup_row, &l, "SELECT size,path,kind,datetime FROM backups ORDER BY unixepoch(datetime) DESC,id DESC", "");
    *out = l.v;
    *n = l.n;
    return rc;
}
