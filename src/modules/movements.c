#include "modules.h"
#include "../services/account_service.h"
#include "../services/tx_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>

static const char *const EXPENSES[] = {"Alimentos", "Vivienda", "Servicios", "Transporte", "Salud", "Educación", "Ocio",
                                       "Tecnología", "Ropa", "Deudas", "Otro gasto"
                                      };
#define N_EXPENSES ((int)(sizeof EXPENSES / sizeof *EXPENSES))

static void add_expense(void)
{
    Tx t = {.type = "gasto"};
    Account a;
    int c;
    con_title("Registrar gasto (x cancela)");
    if (!ask_choice("Categoría", EXPENSES, N_EXPENSES, -1, &c)) return;
    strcpy(t.category, EXPENSES[c]);
    if (!ask_text("Concepto", t.description, sizeof t.description, 1) || !ask_money("Importe", &t.amount) ||
            !pick_account("Cuenta que paga", NULL, &a) || !ask_datetime(t.datetime) ||
            !ask_text("Observaciones (opcional)", t.notes, sizeof t.notes, 0) || !confirm_spending(&a, t.amount))
        return;
    t.account_id = a.id;
    con_result(tx_add(&t), "Gasto registrado.");
}

static void add_transfer(void)
{
    Account from, to;
    int64_t out, in;
    Iso when;
    char text[160];
    con_title("Transferir entre cuentas (no es ingreso ni gasto)");
    if (!pick_account("Cuenta de origen", NULL, &from) || !pick_account("Cuenta de destino", NULL, &to) ||
            !ask_money("Importe que sale", &out))
        return;
    in = out;
    if (strcmp(from.currency, to.currency))
    {
        printf("  Las monedas son distintas (%s y %s).\n", from.currency, to.currency);
        if (!ask_money("Importe que entra", &in)) return;
    }
    if (!ask_datetime(when) || !ask_text("Concepto (opcional)", text, sizeof text, 0) || !confirm_spending(&from, out)) return;
    con_result(transfer_add(from.id, to.id, out, in, when, text), "Transferencia registrada.");
}

static void add_adjust(void)
{
    Account a;
    int64_t balance, real;
    char reason[160];
    con_title("Ajuste manual");
    if (!pick_account("Cuenta", NULL, &a)) return;
    if (account_balance(a.id, INT64_MAX, &balance))
    {
        con_error();
        return;
    }
    printf("  El programa calcula %s.\n", money_str(balance, a.currency));
    if (!ask_signed_money("¿Cuánto hay en realidad?", &real) || !ask_text("Motivo", reason, sizeof reason, 1)) return;
    con_result(adjust_to(a.id, real, reason), "Saldo ajustado con un movimiento.");
}

static void history(void)
{
    static const char *const types[] = {"Todos", "Ingresos", "Gastos", "Transferencias", "Aportes a ahorros", "Retiros", "Intereses", "Ajustes"};
    static const char *const codes[] = {NULL, "ingreso", "gasto", "transferencia", "aporte", "retiro", "interes", "ajuste"};
    Ymd from, to;
    Tx *list;
    int c, n;
    con_title("Historial");
    if (!ask_choice("Tipo", types, 8, 0, &c) || !ask_date_optional("Desde dd/mm/aaaa [principio]", from) ||
            !ask_date_optional("Hasta dd/mm/aaaa [hoy]", to))
        return;
    int all = ask_yes("¿Mostrar también los anulados?");
    TxFilter f = {.type = codes[c], .from = *from ? from : NULL, .to = *to ? to : NULL, .include_voided = all};
    if (tx_list(&f, &list, &n)) con_error();
    else print_movements(list, n);
    free(list);
}

static void void_one(void)
{
    Tx t;
    char reason[160];
    con_title("Anular un movimiento");
    if (!pick_movement(&t)) return;
    if (t.transfer_id) puts("  Se anulan juntos los dos lados de esta operación.");
    if (!ask_text("Motivo", reason, sizeof reason, 1) || !ask_yes("¿Anular?")) return;
    con_result(tx_void(t.id, reason), "Movimiento anulado. Queda en el historial.");
}

static void correct_one(void)
{
    Tx t;
    Account a;
    int64_t amount;
    char text[160], reason[160];
    con_title("Corregir un movimiento (vacío = dejar igual)");
    if (!pick_movement(&t)) return;
    if (t.transfer_id)
    {
        con_warn("Una transferencia o aporte se anula y se vuelve a cargar.");
        return;
    }
    int negative = t.amount < 0;
    amount = negative ? -t.amount : t.amount;
    if (!ask_money_optional("Nuevo importe", &amount) || !ask_text("Nuevo concepto", text, sizeof text, 0)) return;
    if (*text) strcpy(t.description, text);
    if (ask_yes("¿Cambiar la fecha y hora?"))
    {
        if (!ask_datetime(t.datetime)) return;
    }
    if (!con_eof() && ask_yes("¿Cambiar la cuenta?"))
    {
        if (!pick_account("Cuenta", t.currency, &a)) return;
        t.account_id = a.id;
    }
    if (!ask_text("Motivo de la corrección", reason, sizeof reason, 1)) return;
    t.amount = negative ? -amount : amount;
    con_result(tx_correct(t.id, &t, reason), "Corregido: el anterior quedó anulado y se creó uno nuevo.");
}

void movements_menu(void)
{
    static const MenuItem items[] = {{"Registrar gasto", add_expense}, {"Transferir entre cuentas", add_transfer},
        {"Ajuste manual de saldo", add_adjust}, {"Historial", history},
        {"Corregir un movimiento", correct_one}, {"Anular un movimiento", void_one}
    };
    con_menu("Gastos y movimientos", items, 6, NULL, "Volver");
}
