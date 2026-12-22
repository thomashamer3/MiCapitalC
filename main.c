#include "src/database/db.h"
#include "src/modules/modules.h"
#include "src/services/account_service.h"
#include "src/services/backup_service.h"
#include "src/utils/console.h"
#include "src/utils/util.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    static const MenuItem items[] =
    {
        {"Ingresos", incomes_menu},         {"Gastos y movimientos", movements_menu}, {"Cuentas y ahorros", accounts_menu},
        {"Objetivos", goals_menu},          {"Rendimientos", yields_menu},            {"Proyecciones", projections_menu},
        {"Estadísticas", stats_menu},       {"Cotizaciones y tasas", quotes_menu},    {"Planificación", planning_menu},
        {"Copias de seguridad", backups_menu},
    };
    char path[1200];
    const char *env = getenv("MICAPITALC_DB");
    con_init();
    if (argc > 2)
    {
        puts("Uso: MiCapitalC [ruta de la base]");
        return 2;
    }
    if (argc == 2 || (env && *env)) str_copy(path, sizeof path, argc == 2 ? argv[1] : env);
    else if (db_default_path(path, sizeof path))
    {
        con_error();
        return 1;
    }
    if (db_open(path))
    {
        con_error();
        return 1;
    }
    if (backup_daily())
    {
        con_error();    /* sin copia automática se puede seguir */
        con_pause();
    }
    if (snapshot_daily())
    {
        con_error();
        con_pause();
    }
    con_menu("MiCapitalC", items, (int)(sizeof items / sizeof *items), dashboard_show, "Salir");
    db_close();
    return 0;
}
