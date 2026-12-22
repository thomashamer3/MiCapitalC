#ifndef EXPORT_REPO_H
#define EXPORT_REPO_H
typedef struct
{
    const char *name, *value;
    int is_text;
} ExportCell; /* value NULL = vacío */
typedef int (*ExportRowFn)(void *ctx, const ExportCell *cells, int n); /* distinto de 0 corta */
int export_tables(char names[][48], int max, int *n);
int export_rows(const char *table, ExportRowFn fn, void *ctx);
#endif
