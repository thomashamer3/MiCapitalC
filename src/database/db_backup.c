#include "db_backup.h"
#include "db.h"
#include "../utils/util.h"
#include <string.h>

static int copy_db(sqlite3 *dst, sqlite3 *src)
{
    sqlite3_backup *b = sqlite3_backup_init(dst, "main", src, "main");
    if (!b) return fail("No pude iniciar la copia: %s", sqlite3_errmsg(dst));
    int rc = sqlite3_backup_step(b, -1);
    int end = sqlite3_backup_finish(b);
    return rc == SQLITE_DONE && end == SQLITE_OK ? 0 : fail("La copia falló: %s", sqlite3_errstr(rc == SQLITE_DONE ? end : rc));
}

int db_backup_to(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
    {
        fclose(f);
        return fail("Ya existe el archivo '%s'.", path);
    }
    sqlite3 *dst = NULL;
    int rc = -1;
    if (sqlite3_open_v2(path, &dst, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK)
        fail("No pude crear la copia '%s': %s", path, sqlite3_errmsg(dst));
    else
        rc = copy_db(dst, g_db);
    sqlite3_close(dst);
    if (rc == 0) rc = db_check_file(path);
    if (rc) remove(path); /* una copia incompleta engaña */
    return rc;
}

static int first_is_ok(void *ctx, int n, char **v, char **names)
{
    (void)names;
    *(int *)ctx = n > 0 && v[0] && strcmp(v[0], "ok") == 0;
    return 0;
}

static int set_int(void *ctx, int n, char **v, char **names)
{
    (void)names;
    if (n > 0 && v[0]) sscanf(v[0], "%d", (int *)ctx);
    return 0;
}

static int count_row(void *ctx, int n, char **v, char **names)
{
    (void)n;
    (void)v;
    (void)names;
    ++*(int *)ctx;
    return 0;
}

int db_check_file(const char *path)
{
    sqlite3 *db = NULL;
    int ok = 0, app = 0, version = 0, broken = 0, current = 0, rc;
    if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK ||
            sqlite3_exec(db, "PRAGMA trusted_schema=OFF; PRAGMA integrity_check", first_is_ok, &ok, NULL) != SQLITE_OK || !ok)
        rc = fail("El archivo '%s' no existe o está dañado.", path);
    else if (sqlite3_exec(db, "PRAGMA application_id", set_int, &app, NULL) != SQLITE_OK || app != DB_APP_ID)
        rc = fail("El archivo '%s' no es una copia de MiCapitalC.", path);
    else if (sqlite3_exec(db, "PRAGMA foreign_key_check", count_row, &broken, NULL) != SQLITE_OK || broken)
        rc = fail("La copia '%s' tiene datos inconsistentes.", path);
    else if (sqlite3_exec(db, "PRAGMA user_version", set_int, &version, NULL) != SQLITE_OK ||
             sqlite3_exec(g_db, "PRAGMA user_version", set_int, &current, NULL) != SQLITE_OK || version < 1 || version > current)
        rc = fail("La copia '%s' es de otra versión del programa.", path);
    else
        rc = 0;
    sqlite3_close(db);
    return rc;
}

int db_restore_from(const char *path)
{
    sqlite3 *src = NULL;
    if (db_check_file(path)) return -1;
    int rc = -1;
    if (sqlite3_open_v2(path, &src, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK)
        fail("No pude abrir la copia: %s", sqlite3_errmsg(src));
    else
        rc = copy_db(g_db, src);
    sqlite3_close(src);
    return rc ? -1 : db_migrate();
}
