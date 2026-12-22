#include "export_repo.h"
#include "../database/db.h"
#include "../utils/util.h"

typedef struct
{
    char (*names)[48];
    int max, n;
} Names;

static int name_row(sqlite3_stmt *st, void *ctx)
{
    Names *s = ctx;
    if (s->n >= s->max) return 1;
    db_col(st, 0, s->names[s->n++], 48);
    return 0;
}

int export_tables(char names[][48], int max, int *n)
{
    Names s = {names, max, 0};
    int rc = db_each(name_row, &s, "SELECT name FROM sqlite_schema WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name", "");
    *n = s.n;
    return rc;
}

typedef struct
{
    ExportRowFn fn;
    void *ctx;
} RowCall;

static int export_row(sqlite3_stmt *st, void *ctx)
{
    RowCall *call = ctx;
    ExportCell cells[32];
    int n = sqlite3_column_count(st);
    if (n > 32) n = 32;
    for (int i = 0; i < n; i++)
    {
        cells[i].name = sqlite3_column_name(st, i);
        cells[i].is_text = sqlite3_column_type(st, i) == SQLITE_TEXT;
        cells[i].value = (const char *)sqlite3_column_text(st, i);
    }
    return call->fn(call->ctx, cells, n);
}

int export_rows(const char *table, ExportRowFn fn, void *ctx)
{
    RowCall call = {fn, ctx};
    char *sql = sqlite3_mprintf("SELECT * FROM \"%w\"", table);
    if (!sql) return fail("Sin memoria.");
    int rc = db_each(export_row, &call, sql, "");
    sqlite3_free(sql);
    return rc;
}
