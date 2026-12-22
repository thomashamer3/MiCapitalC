#ifndef DB_H
#define DB_H
#include "../../sqlite3.h"
#include <stddef.h>
#include <stdint.h>

#define DB_APP_ID 0x4D434150 /* "MCAP" */

extern sqlite3 *g_db; /* única conexión del programa */

int db_open(const char *path); /* abre, comprueba y migra */
void db_close(void);
int db_migrate(void);
int db_version_supported(void);
int db_default_path(char *out, size_t size); /* crea la carpeta si falta */
const char *db_path(void);

int db_begin(void);
int db_end(int rc); /* confirma si rc == 0; si no, deshace. Devuelve el resultado final. */

/* Formato: i = int, l = int64_t, L = int64_t con 0 -> NULL, s = texto (NULL permitido). */
int db_run(const char *sql, const char *fmt, ...);
int db_i64(int64_t *out, const char *sql, const char *fmt, ...);              /* sin filas -> 0 */
int db_text(char *out, size_t size, const char *sql, const char *fmt, ...);   /* sin filas -> "" */
typedef int (*DbRow)(sqlite3_stmt *st, void *ctx);                            /* distinto de 0 corta */
int db_each(DbRow row, void *ctx, const char *sql, const char *fmt, ...);
int64_t db_last_id(void);
void db_col(sqlite3_stmt *st, int col, char *out, size_t size);
#endif
