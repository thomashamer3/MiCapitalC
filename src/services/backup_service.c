#include "backup_service.h"
#include "../../third_party/cjson/cJSON.h"
#include "../database/db.h"
#include "../database/db_backup.h"
#include "../repositories/export_repo.h"
#include "../repositories/misc_repo.h"
#include "../repositories/tx_repo.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* Ruta nueva junto a la base: <carpeta>/<nombre>-AAAAMMDD-HHMMSS[-n]<ext> */
static int new_path(const char *folder, const char *name, const char *ext, char *out, size_t size)
{
    char dir[400];
    Iso now;
    struct stat st;
    iso_now(now);
    path_dir(db_path(), dir, sizeof dir);
    if (strlen(dir) + 80 > size) return fail("La ruta es demasiado larga.");
    int n = snprintf(out, size, "%s%s", dir, folder);
    dir_make(out);
    for (int i = 0; i < 100; i++)
    {
        char suffix[16] = "";
        if (i) snprintf(suffix, sizeof suffix, "-%d", i);
        snprintf(out + n, size - (size_t)n, "/%s-%.4s%.2s%.2s-%.2s%.2s%.2s%s%s", name, now, now + 5, now + 8, now + 11,
                 now + 14, now + 17, suffix, ext);
        if (stat(out, &st)) return 0;
    }
    return fail("No pude elegir un nombre de archivo libre.");
}

static int log_backup(const char *kind, const char *path)
{
    BackupEntry b = {0};
    struct stat st;
    if (stat(path, &st) == 0) b.size = st.st_size;
    str_copy(b.kind, sizeof b.kind, kind);
    str_copy(b.path, sizeof b.path, path);
    iso_now(b.datetime);
    return backup_log(&b);
}

int backup_make(const char *kind, char *path, size_t size)
{
    return new_path("backups", "micapital", ".db", path, size) || db_backup_to(path) || log_backup(kind, path) ? -1 : 0;
}

int backup_daily(void)
{
    BackupEntry *list;
    int n, done = 0;
    char path[512];
    Ymd today;
    ymd_today(today);
    if (backup_list(&list, &n)) return -1;
    for (int i = 0; i < n; i++) done |= !strcmp(list[i].kind, "automatico") && !strncmp(list[i].datetime, today, 10);
    free(list);
    return done ? 0 : backup_make("automatico", path, sizeof path);
}

int backup_restore(const char *path, char *safety, size_t size)
{
    BackupEntry *history;
    int n;
    if (db_check_file(path) || backup_make("previo_restaurar", safety, size) || backup_list(&history, &n)) return -1;
    int rc = db_restore_from(path);
    /* El historial de copias vive en la base: se vuelve a cargar para no perder lo más nuevo. */
    if (rc == 0 && (rc = db_begin()) == 0)
    {
        for (int i = n - 1; rc == 0 && i >= 0; i--) rc = backup_log(&history[i]);
        if (rc == 0) rc = log_backup("restaurado", path);
        rc = db_end(rc);
    }
    free(history);
    return rc;
}

/* --- CSV --- */
static void csv_cell(FILE *f, const char *text, int is_text)
{
    if (!is_text)
    {
        fputs(text, f);
        return;
    }
    fputc('"', f);
    /* El apóstrofo evita que Excel ejecute como fórmula un texto que empieza así. */
    if (*text && strchr("=+-@", *text)) fputc('\'', f);
    for (; *text; text++)
    {
        if (*text == '"') fputc('"', f);
        fputc(*text, f);
    }
    fputc('"', f);
}

typedef struct
{
    FILE *f;
    int header;
} CsvFile;

static int csv_row(void *ctx, const ExportCell *c, int n)
{
    CsvFile *csv = ctx;
    if (!csv->header++)
    {
        for (int i = 0; i < n; i++) fprintf(csv->f, "%s%s", i ? ";" : "", c[i].name);
        fputs("\r\n", csv->f);
    }
    for (int i = 0; i < n; i++)
    {
        if (i) fputc(';', csv->f);
        csv_cell(csv->f, c[i].value ? c[i].value : "", c[i].is_text);
    }
    fputs("\r\n", csv->f);
    return 0;
}

static FILE *csv_open(const char *dir, const char *name)
{
    char path[640];
    if (snprintf(path, sizeof path, "%s/%s.csv", dir, name) >= (int)sizeof path)
    {
        fail("La ruta es demasiado larga.");
        return NULL;
    }
    FILE *f = fopen(path, "wb");
    if (!f) fail("No pude crear '%s'.", path);
    else fputs("\xEF\xBB\xBF", f); /* para que Excel reconozca los acentos */
    return f;
}

static int close_file(FILE *f)
{
    int bad = ferror(f);
    return fclose(f) || bad ? fail("No se pudo escribir el archivo completo.") : 0;
}

/* Versión para leer en una planilla: importes con decimales y nombres de cuenta. */
static int csv_movements(const char *dir)
{
    Tx *list;
    int n;
    if (tx_list(&(TxFilter)
{
    .include_voided = 1
}, &list, &n)) return -1;
    FILE *f = csv_open(dir, "movimientos_legibles");
    int rc = f ? 0 : -1;
    if (f)
    {
        fputs("Número;Fecha y hora;Cuenta;Moneda;Tipo;Importe;Concepto;Categoría;Observaciones;Anulado\r\n", f);
        for (int i = 0; i < n; i++)
        {
            Tx *t = &list[i];
            unsigned long long v = t->amount < 0 ? 0 - (unsigned long long)t->amount : (unsigned long long)t->amount;
            fprintf(f, "%lld;%s;", (long long)t->id, t->datetime);
            csv_cell(f, t->account, 1);
            fprintf(f, ";%s;%s;%s%llu,%02llu;", t->currency, t->type, t->amount < 0 ? "-" : "", v / 100, v % 100);
            csv_cell(f, t->description, 1);
            fputc(';', f);
            csv_cell(f, t->category, 1);
            fputc(';', f);
            csv_cell(f, t->notes, 1);
            fprintf(f, ";%s\r\n", *t->voided_at ? "sí" : "no");
        }
        rc = close_file(f);
    }
    free(list);
    return rc;
}

int export_csv(char *dir, size_t size)
{
    char names[32][48];
    int n;
    if (new_path("exportaciones", "csv", "", dir, size) || export_tables(names, 32, &n)) return -1;
    dir_make(dir);
    for (int i = 0; i < n; i++)
    {
        CsvFile csv = {csv_open(dir, names[i]), 0};
        if (!csv.f) return -1;
        int rc = export_rows(names[i], csv_row, &csv);
        if (close_file(csv.f) || rc) return -1;
    }
    return csv_movements(dir);
}

/* --- JSON --- */
static int json_row(void *ctx, const ExportCell *c, int n)
{
    cJSON *row = cJSON_CreateObject();
    for (int i = 0; row && i < n; i++)
    {
        cJSON *added = !c[i].value ? cJSON_AddNullToObject(row, c[i].name)
                       : c[i].is_text ? cJSON_AddStringToObject(row, c[i].name, c[i].value)
                       : cJSON_AddRawToObject(row, c[i].name, c[i].value); /* entero exacto: cJSON usa double */
        if (!added)
        {
            cJSON_Delete(row);
            row = NULL;
        }
    }
    if (!row)
    {
        fail("Sin memoria.");
        cJSON_AddNullToObject(ctx, "error");
        return 1;
    }
    cJSON_AddItemToArray(ctx, row);
    return 0;
}

int export_json(char *path, size_t size)
{
    char names[32][48];
    int n, rc = 0;
    Iso now;
    if (new_path("exportaciones", "micapital", ".json", path, size) || export_tables(names, 32, &n)) return -1;
    iso_now(now);
    cJSON *root = cJSON_CreateObject();
    if (!root) return fail("Sin memoria.");
    cJSON_AddStringToObject(root, "exportado", now);
    cJSON_AddStringToObject(root, "unidades", "importes en centavos; tasas y cotizaciones en millonésimas");
    for (int i = 0; rc == 0 && i < n; i++)
    {
        cJSON *rows = cJSON_AddArrayToObject(root, names[i]);
        rc = rows ? export_rows(names[i], json_row, rows) : fail("Sin memoria.");
    }
    char *text = rc == 0 ? cJSON_Print(root) : NULL;
    cJSON_Delete(root);
    if (rc) return -1;
    if (!text) return fail("Sin memoria.");
    FILE *f = fopen(path, "wb");
    if (!f) rc = fail("No pude crear '%s'.", path);
    else
    {
        fputs(text, f);
        rc = close_file(f);
    }
    cJSON_free(text);
    return rc;
}
