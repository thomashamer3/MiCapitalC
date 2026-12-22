#include "modules.h"
#include "../repositories/misc_repo.h"
#include "../services/backup_service.h"
#include "../utils/console.h"
#include <stdlib.h>
#include <string.h>

static void make(void)
{
    char path[512];
    if (con_result(backup_make("manual", path, sizeof path), "Copia guardada y comprobada.") == 0) printf("  %s\n", path);
}

static void history(void)
{
    BackupEntry *list;
    int n;
    if (backup_list(&list, &n))
    {
        con_error();
        return;
    }
    if (n == 0) puts("  Sin copias.");
    for (int i = 0; i < n; i++)
        printf("  %2d. %s  %s  %lld KB\n      %s\n", i + 1, iso_human(list[i].datetime),
               !strcmp(list[i].kind, "automatico") ? "automática" : !strcmp(list[i].kind, "manual") ? "manual"
               : !strcmp(list[i].kind, "restaurado") ? "restauración" : "previa a restaurar",
               (long long)(list[i].size / 1024), list[i].path);
    free(list);
}

static void restore(void)
{
    char text[512], path[512], safety[512];
    BackupEntry *list;
    int n;
    con_title("Restaurar una copia");
    history();
    if (!ask_text("Número de la lista o ruta del archivo", text, sizeof text, 1)) return;
    strcpy(path, text);
    if (strspn(text, "0123456789") == strlen(text))
    {
        if (backup_list(&list, &n))
        {
            con_error();
            return;
        }
        int i = atoi(text);
        if (i >= 1 && i <= n) strcpy(path, list[i - 1].path);
        free(list);
        if (i < 1 || i > n)
        {
            con_warn("Ese número no está en la lista.");
            return;
        }
    }
    con_warn("Se reemplazan los datos actuales. Antes se guarda una copia de seguridad.");
    if (!ask_yes("¿Restaurar?")) return;
    if (con_result(backup_restore(path, safety, sizeof safety), "Copia restaurada.") == 0) printf("  Los datos anteriores quedaron en %s\n", safety);
}

static void csv(void)
{
    char dir[512];
    if (con_result(export_csv(dir, sizeof dir), "CSV exportados (separados por punto y coma).") == 0) printf("  %s\n", dir);
}

static void json(void)
{
    char path[512];
    if (con_result(export_json(path, sizeof path), "JSON exportado.") == 0) printf("  %s\n", path);
}

void backups_menu(void)
{
    static const MenuItem items[] = {{"Hacer una copia ahora", make}, {"Historial de copias", history}, {"Restaurar una copia", restore},
        {"Exportar CSV", csv}, {"Exportar JSON", json}
    };
    con_menu("Copias de seguridad", items, 5, NULL, "Volver");
}
