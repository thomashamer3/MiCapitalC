#include "modules.h"
#include "../services/tx_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include <stdlib.h>
#include <string.h>

static const char *const CATEGORIES[] = {"Sueldo mensual", "Aguinaldo", "Bonificación", "Horas extras", "Trabajo adicional",
                                         "Venta", "Regalo", "Otro ingreso"
                                        };
#define N_CATEGORIES ((int)(sizeof CATEGORIES / sizeof *CATEGORIES))

static void add(void)
{
    Tx t = {.type = "ingreso"};
    Account a;
    int c;
    con_title("Registrar ingreso (x cancela)");
    if (!ask_choice("Categoría", CATEGORIES, N_CATEGORIES, 0, &c)) return;
    strcpy(t.category, CATEGORIES[c]);
    if (!ask_text("Concepto", t.description, sizeof t.description, 1) || !ask_money("Importe", &t.amount) ||
            !pick_account("Cuenta que recibe", NULL, &a) || !ask_datetime(t.datetime))
        return;
    if (c < 4)
    {
        Ym period;
        if (!ask_month("Mes al que corresponde mm/aaaa [este mes]", period) ||
                !ask_text("Empleador (opcional)", t.employer, sizeof t.employer, 0))
            return;
        snprintf(t.period, sizeof t.period, "%s", period);
    }
    if (!ask_text("Observaciones (opcional)", t.notes, sizeof t.notes, 0)) return;
    t.account_id = a.id;
    con_result(tx_add(&t), "Ingreso registrado.");
}

static void show(const TxFilter *f)
{
    Tx *list;
    int n;
    if (tx_list(f, &list, &n)) con_error();
    else print_movements(list, n);
    free(list);
}

static void list_month(void)
{
    Ym month;
    if (ask_month("Mes mm/aaaa [este mes]", month)) show(&(TxFilter)
    {
        .type = "ingreso", .month = month
    });
}

static void list_all(void)
{
    show(&(TxFilter)
    {
        .type = "ingreso"
    });
}

void incomes_menu(void)
{
    static const MenuItem items[] = {{"Registrar sueldo u otro ingreso", add}, {"Ver ingresos de un mes", list_month},
        {"Ver todos los ingresos", list_all}
    };
    con_menu("Ingresos", items, 3, NULL, "Volver");
}
