#include "db.h"
#include "../utils/util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

sqlite3 *g_db;

static int db_fail(void)
{
    return fail("Base de datos: %s", sqlite3_errmsg(g_db));
}

#define DATETIME_OK(col) "unixepoch(" col ") IS NOT NULL"

static const char *const MIGRATIONS[] =
{
    /* 1: esquema inicial */
    "CREATE TABLE accounts("
    " id INTEGER PRIMARY KEY, name TEXT NOT NULL COLLATE NOCASE UNIQUE CHECK(length(name)>0),"
    " type TEXT NOT NULL CHECK(type IN('efectivo','banco','billetera','divisa','plazo_fijo','inversion','otra')),"
    " currency TEXT NOT NULL CHECK(length(currency)=3), initial_balance INTEGER NOT NULL DEFAULT 0,"
    " available INTEGER NOT NULL DEFAULT 1 CHECK(available IN(0,1)),"
    " created_at TEXT NOT NULL CHECK(" DATETIME_OK("created_at") "),"
    " archived INTEGER NOT NULL DEFAULT 0 CHECK(archived IN(0,1)));"

    "CREATE TABLE goals("
    " id INTEGER PRIMARY KEY, name TEXT NOT NULL, target_amount INTEGER NOT NULL CHECK(target_amount>0),"
    " currency TEXT NOT NULL CHECK(length(currency)=3), priority INTEGER NOT NULL CHECK(priority BETWEEN 1 AND 3),"
    " category TEXT NOT NULL DEFAULT '', desired_date TEXT,"
    " status TEXT NOT NULL CHECK(status IN('quiero','ahorrando','listo','comprado','descartado')),"
    " created_at TEXT NOT NULL, closed_at TEXT);"

    "CREATE TABLE transactions("
    " id INTEGER PRIMARY KEY, account_id INTEGER NOT NULL REFERENCES accounts(id),"
    " type TEXT NOT NULL CHECK(type IN('ingreso','gasto','transferencia','aporte','retiro','interes','ajuste')),"
    " amount INTEGER NOT NULL CHECK(typeof(amount)='integer' AND amount<>0),"
    " datetime TEXT NOT NULL CHECK(" DATETIME_OK("datetime") "),"
    " description TEXT NOT NULL DEFAULT '', category TEXT NOT NULL DEFAULT '', notes TEXT NOT NULL DEFAULT '',"
    " transfer_id INTEGER, goal_id INTEGER REFERENCES goals(id), corrects_id INTEGER REFERENCES transactions(id),"
    " created_at TEXT NOT NULL, voided_at TEXT, void_reason TEXT,"
    " CHECK(type<>'ingreso' OR amount>0), CHECK(type<>'gasto' OR amount<0),"
    " CHECK((type IN('transferencia','aporte','retiro'))=(transfer_id IS NOT NULL)));"
    "CREATE INDEX tx_account ON transactions(account_id, unixepoch(datetime));"
    "CREATE INDEX tx_when ON transactions(unixepoch(datetime));"
    "CREATE INDEX tx_transfer ON transactions(transfer_id);"
    "CREATE TRIGGER tx_no_delete BEFORE DELETE ON transactions"
    " BEGIN SELECT RAISE(ABORT,'Los movimientos no se borran: se anulan.'); END;"
    "CREATE TRIGGER tx_no_change BEFORE UPDATE OF id,account_id,type,amount,datetime,description,category,notes,"
    " transfer_id,goal_id,corrects_id,created_at ON transactions"
    " BEGIN SELECT RAISE(ABORT,'Los movimientos no se modifican: se corrigen con otro.'); END;"
    "CREATE TRIGGER tx_void_once BEFORE UPDATE ON transactions WHEN OLD.voided_at IS NOT NULL"
    " BEGIN SELECT RAISE(ABORT,'El movimiento ya está anulado.'); END;"

    "CREATE TABLE income_details("
    " transaction_id INTEGER PRIMARY KEY REFERENCES transactions(id), category TEXT NOT NULL,"
    " period TEXT NOT NULL DEFAULT '', employer TEXT NOT NULL DEFAULT '');"

    "CREATE TABLE goal_contributions("
    " id INTEGER PRIMARY KEY, goal_id INTEGER NOT NULL REFERENCES goals(id),"
    " amount INTEGER NOT NULL CHECK(amount<>0), datetime TEXT NOT NULL,"
    " transaction_id INTEGER NOT NULL UNIQUE REFERENCES transactions(id));"
    "CREATE INDEX contribution_goal ON goal_contributions(goal_id);"
    "CREATE TRIGGER contribution_no_delete BEFORE DELETE ON goal_contributions"
    " BEGIN SELECT RAISE(ABORT,'Los aportes no se borran: se anulan.'); END;"
    "CREATE TRIGGER contribution_no_change BEFORE UPDATE ON goal_contributions"
    " BEGIN SELECT RAISE(ABORT,'Los aportes no se modifican.'); END;"

    "CREATE TABLE interest_rates("
    " id INTEGER PRIMARY KEY, account_id INTEGER NOT NULL REFERENCES accounts(id),"
    " rate INTEGER NOT NULL CHECK(rate>=0)," /* millonésimas: 355000 = 35,5 % */
    " rate_type TEXT NOT NULL CHECK(rate_type IN('TNA','TEA','mensual','diaria')),"
    " valid_from TEXT NOT NULL, UNIQUE(account_id, valid_from));"

    "CREATE TABLE exchange_rates("
    " id INTEGER PRIMARY KEY, base_currency TEXT NOT NULL, quote_currency TEXT NOT NULL,"
    " rate INTEGER NOT NULL CHECK(rate>0), sell_rate INTEGER," /* millonésimas; rate = compra */
    " datetime TEXT NOT NULL CHECK(" DATETIME_OK("datetime") "), source TEXT NOT NULL,"
    " UNIQUE(base_currency, quote_currency, source, datetime));"

    "CREATE TABLE indicators("
    " id INTEGER PRIMARY KEY, name TEXT NOT NULL, date TEXT NOT NULL, value INTEGER NOT NULL," /* ppm */
    " source TEXT NOT NULL, saved_at TEXT NOT NULL, UNIQUE(name, date));"

    "CREATE TABLE balance_snapshots("
    " id INTEGER PRIMARY KEY, account_id INTEGER NOT NULL REFERENCES accounts(id),"
    " balance INTEGER NOT NULL, datetime TEXT NOT NULL CHECK(" DATETIME_OK("datetime") "));"
    "CREATE INDEX snapshot_account ON balance_snapshots(account_id, datetime);"

    "CREATE TABLE reminders("
    " id INTEGER PRIMARY KEY, title TEXT NOT NULL,"
    " kind TEXT NOT NULL CHECK(kind IN('sueldo','pago','objetivo','revision','otro')),"
    " due_date TEXT NOT NULL, amount INTEGER, recurrence TEXT NOT NULL CHECK(recurrence IN('no','mensual','anual')),"
    " anchor_day INTEGER NOT NULL, done_at TEXT, created_at TEXT NOT NULL);"

    "CREATE TABLE journal("
    " id INTEGER PRIMARY KEY, datetime TEXT NOT NULL, topic TEXT NOT NULL DEFAULT '', text TEXT NOT NULL,"
    " goal_id INTEGER REFERENCES goals(id), transaction_id INTEGER REFERENCES transactions(id));"

    "CREATE TABLE settings(key TEXT PRIMARY KEY, value TEXT NOT NULL);"

    "CREATE TABLE backups("
    " id INTEGER PRIMARY KEY, path TEXT NOT NULL, datetime TEXT NOT NULL,"
    " kind TEXT NOT NULL CHECK(kind IN('automatico','manual','previo_restaurar','restaurado')),"
    " size INTEGER NOT NULL, UNIQUE(path, datetime, kind));",
};
#define N_MIGRATIONS ((int)(sizeof MIGRATIONS / sizeof *MIGRATIONS))

static int exec(const char *sql)
{
    return sqlite3_exec(g_db, sql, NULL, NULL, NULL) == SQLITE_OK ? 0 : db_fail();
}

int db_begin(void)
{
    return exec("BEGIN IMMEDIATE");
}

int db_end(int rc)
{
    if (rc == 0 && (rc = exec("COMMIT")) == 0) return 0;
    sqlite3_exec(g_db, "ROLLBACK", NULL, NULL, NULL); /* conserva el primer mensaje de error */
    return -1;
}

int db_version_supported(void)
{
    int64_t version, app, tables;
    if (db_i64(&version, "PRAGMA user_version", "") || db_i64(&app, "PRAGMA application_id", "") ||
            db_i64(&tables, "SELECT count(*) FROM sqlite_schema", ""))
        return -1;
    if (tables > 0 && app != DB_APP_ID) return fail("El archivo no es una base de MiCapitalC.");
    if (version > N_MIGRATIONS) return fail("La base es de una versión más nueva del programa.");
    return 0;
}

int db_migrate(void)
{
    int64_t version;
    char sql[96];
    if (db_version_supported() || db_i64(&version, "PRAGMA user_version", "")) return -1;
    for (int i = (int)version; i < N_MIGRATIONS; i++)
    {
        if (db_begin()) return -1;
        snprintf(sql, sizeof sql, "PRAGMA application_id=%d; PRAGMA user_version=%d;", DB_APP_ID, i + 1);
        int rc = exec(MIGRATIONS[i]);
        if (rc == 0) rc = exec(sql);
        if (db_end(rc)) return -1;
    }
    return 0;
}

int db_open(const char *path)
{
    if (sqlite3_open_v2(path, &g_db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK)
    {
        fail("No pude abrir la base '%s': %s", path, sqlite3_errmsg(g_db));
        db_close();
        return -1;
    }
    sqlite3_busy_timeout(g_db, 3000);
    sqlite3_extended_result_codes(g_db, 1);
    if (exec("PRAGMA foreign_keys=ON; PRAGMA trusted_schema=OFF;") || db_migrate())
    {
        db_close();
        return -1;
    }
    return 0;
}

void db_close(void)
{
    sqlite3_close(g_db);
    g_db = NULL;
}

const char *db_path(void)
{
    return sqlite3_db_filename(g_db, "main");
}
int64_t db_last_id(void)
{
    return sqlite3_last_insert_rowid(g_db);
}

int db_default_path(char *out, size_t size)
{
#ifdef _WIN32
    const char *base = getenv("APPDATA"), *sep = "\\";
#else
    const char *base = getenv("HOME"), *sep = "/";
#endif
    if (!base || !*base) return fail("No encuentro tu carpeta de datos. Indicá la base: MiCapitalC ruta.db");
    char dir[1024];
#ifdef _WIN32
    snprintf(dir, sizeof dir, "%s\\MiCapitalC", base);
#else
    snprintf(dir, sizeof dir, "%s/.micapitalc", base);
#endif
    dir_make(dir); /* si falla, lo avisa db_open */
    int n = snprintf(out, size, "%s%smicapital.db", dir, sep);
    return n > 0 && (size_t)n < size ? 0 : fail("La ruta de la base es demasiado larga.");
}

static sqlite3_stmt *prepare(const char *sql, const char *fmt, va_list ap)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &st, NULL) != SQLITE_OK)
    {
        db_fail();
        return NULL;
    }
    for (int i = 1; *fmt; fmt++, i++)
    {
        int rc;
        if (*fmt == 's')
        {
            rc = sqlite3_bind_text(st, i, va_arg(ap, const char *), -1, SQLITE_TRANSIENT);
        }
        else
        {
            int64_t v = *fmt == 'i' ? va_arg(ap, int) : va_arg(ap, int64_t);
            rc = *fmt == 'L' && v == 0 ? sqlite3_bind_null(st, i) : sqlite3_bind_int64(st, i, v);
        }
        if (rc != SQLITE_OK)
        {
            db_fail();
            sqlite3_finalize(st);
            return NULL;
        }
    }
    return st;
}

static int each(DbRow row, void *ctx, const char *sql, const char *fmt, va_list ap)
{
    sqlite3_stmt *st = prepare(sql, fmt, ap);
    if (!st) return -1;
    int rc, stop = 0;
    while (!stop && (rc = sqlite3_step(st)) == SQLITE_ROW) stop = row ? row(st, ctx) : 0;
    int result = stop || rc == SQLITE_DONE ? 0 : db_fail();
    sqlite3_finalize(st);
    return result;
}

int db_each(DbRow row, void *ctx, const char *sql, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int rc = each(row, ctx, sql, fmt, ap);
    va_end(ap);
    return rc;
}

int db_run(const char *sql, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int rc = each(NULL, NULL, sql, fmt, ap);
    va_end(ap);
    return rc;
}

static int row_i64(sqlite3_stmt *st, void *ctx)
{
    *(int64_t *)ctx = sqlite3_column_int64(st, 0);
    return 1;
}

int db_i64(int64_t *out, const char *sql, const char *fmt, ...)
{
    va_list ap;
    *out = 0;
    va_start(ap, fmt);
    int rc = each(row_i64, out, sql, fmt, ap);
    va_end(ap);
    return rc;
}

void db_col(sqlite3_stmt *st, int col, char *out, size_t size)
{
    str_copy(out, size, (const char *)sqlite3_column_text(st, col));
}

typedef struct
{
    char *out;
    size_t size;
} TextTarget;

static int row_text(sqlite3_stmt *st, void *ctx)
{
    TextTarget *t = ctx;
    db_col(st, 0, t->out, t->size);
    return 1;
}

int db_text(char *out, size_t size, const char *sql, const char *fmt, ...)
{
    va_list ap;
    TextTarget t = {out, size};
    out[0] = '\0';
    va_start(ap, fmt);
    int rc = each(row_text, &t, sql, fmt, ap);
    va_end(ap);
    return rc;
}
