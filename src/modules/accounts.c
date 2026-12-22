#include "modules.h"
#include "../services/account_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *const TYPES[] = {"Efectivo", "Cuenta bancaria", "Billetera virtual (Mercado Pago, Ualá)", "Dólares u otra moneda",
                                    "Plazo fijo", "Inversión", "Otra"
                                   };
static const char *const CODES[] = {"efectivo", "banco", "billetera", "divisa", "plazo_fijo", "inversion", "otra"};

static void balances(void)
{
    Portfolio p;
    if (portfolio_load(&p, NULL))
    {
        con_error();
        return;
    }
    printf("%s  ", C_DIM);
    con_cell("Cuenta", 22);
    con_cell("Tipo", 11);
    con_cell("Saldo", -20);
    con_cell("Apartado", -18);
    con_cell("En pesos", -20);
    printf("Uso%s\n", C_RESET);
    for (int i = 0; i < p.n; i++)
    {
        AccountStatus *s = &p.items[i];
        if (s->account.archived) continue;
        printf("  ");
        con_cell(s->account.name, 22);
        con_cell(s->account.type, 11);
        con_cell(money_str(s->balance, s->account.currency), -20);
        con_cell(money_str(s->reserved, s->account.currency), -18);
        con_cell(s->has_rate ? money_str(s->base, BASE_CURRENCY) : "sin cotización", -20);
        puts(s->account.available ? "disponible" : "ahorro");
    }
    printf("\n  Total %s = disponible %s + ahorrado %s\n", money_str(p.total, BASE_CURRENCY), money_str(p.available, BASE_CURRENCY),
           money_str(p.saved, BASE_CURRENCY));
    warn_missing_rates(p.missing);
    portfolio_free(&p);
}

static int ask_opening(Iso out)
{
    Ymd day, today;
    ymd_today(today);
    for (;;)
    {
        if (!ask_date("Fecha de apertura dd/mm/aaaa [hoy]", day)) return 0;
        if (strcmp(day, today) > 0)
        {
            puts("  La fecha de apertura no puede ser futura.");
            continue;
        }
        return ymd_start_iso(day, out) == 0;
    }
}

static void create(void)
{
    Account a = {0};
    char currency[8];
    int c;
    con_title("Nueva cuenta (x cancela)");
    if (!ask_text("Nombre", a.name, sizeof a.name, 1) || !ask_choice("Tipo", TYPES, 7, -1, &c)) return;
    strcpy(a.type, CODES[c]);
    do
    {
        if (!ask_text("Moneda [ARS]", currency, sizeof currency, 0)) return;
        if (!*currency) strcpy(currency, BASE_CURRENCY);
        for (char *p = currency; *p; p++) *p = (char)toupper((unsigned char)*p);
        if (!currency_valid(currency)) puts("  Son tres letras: ARS, USD, EUR.");
    }
    while (!currency_valid(currency));
    strcpy(a.currency, currency);
    if (!ask_signed_money("Saldo inicial (0 si está vacía)", &a.initial_balance) || !ask_opening(a.created_at)) return;
    a.available = ask_yes("¿Es dinero disponible para gastar? (n = ahorro)");
    if (con_eof()) return;
    con_result(account_create(&a), "Cuenta creada.");
}

static void edit(void)
{
    Account a;
    char name[64];
    con_title("Editar cuenta (vacío = dejar igual)");
    if (!pick_account("Cuenta", NULL, &a) || !ask_text("Nuevo nombre", name, sizeof name, 0)) return;
    if (*name) strcpy(a.name, name);
    if (ask_yes(a.available ? "Hoy es disponible. ¿Pasarla a ahorro?" : "Hoy es ahorro. ¿Pasarla a disponible?")) a.available = !a.available;
    if (!con_eof() && ask_yes("¿Cambiar la fecha de apertura?") && !ask_opening(a.created_at)) return;
    if (con_eof()) return;
    con_result(account_edit(&a), "Cuenta actualizada.");
}

static void close_account(void)
{
    Account a;
    if (pick_account("Cuenta", NULL, &a) && ask_yes("¿Archivar? No se borra nada"))
        con_result(account_close(a.id), "Cuenta archivada.");
}

static void reopen_account(void)
{
    Account *list;
    int n, closed = 0, choice;
    if (account_list(&list, &n, 1))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++) if (list[i].archived)
        {
            list[closed++] = list[i];
            printf("   %2d. %s\n", closed, list[closed - 1].name);
        }
    if (!closed) puts("  No hay cuentas archivadas.");
    else if (ask_int("Cuenta", 1, closed, -1, &choice))
    {
        list[choice - 1].archived = 0;
        con_result(account_update(&list[choice - 1]), "Cuenta reactivada.");
    }
    free(list);
}

static void history(void)
{
    Account a;
    Tx *list;
    int n;
    if (!pick_account("Cuenta", NULL, &a)) return;
    printf("  Abierta el %s con %s\n", iso_human(a.created_at), money_str(a.initial_balance, a.currency));
    if (tx_list(&(TxFilter)
{
    .account_id = a.id, .include_voided = 1
}, &list, &n)) con_error();
    else print_movements(list, n);
    free(list);
}

void accounts_menu(void)
{
    static const MenuItem items[] = {{"Nueva cuenta", create}, {"Historial de una cuenta", history}, {"Editar cuenta", edit},
        {"Archivar cuenta", close_account}, {"Reactivar cuenta archivada", reopen_account}
    };
    con_menu("Cuentas y ahorros", items, 5, balances, "Volver");
}
