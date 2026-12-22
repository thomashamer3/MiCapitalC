#include "modules.h"
#include "../repositories/rates_repo.h"
#include "../services/account_service.h"
#include "../services/stats_service.h"
#include "../services/tx_service.h"
#include "../services/yield_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include <stdlib.h>
#include <string.h>

static void summary(void)
{
    Account *list;
    int n;
    int64_t total, daily;
    if (account_list(&list, &n, 0))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
    {
        YieldInfo y;
        const char *cur = list[i].currency;
        if (yield_info(&list[i], &y))
        {
            con_error();
            break;
        }
        printf("\n  %s%s%s\n", C_BOLD, list[i].name, C_RESET);
        if (y.has_rate)
        {
            printf("    Tasa cargada: %s %s desde el %s\n", rate_str(y.rate), y.type, ymd_human(y.valid_from));
            printf("    Diaria %s · mensual %s · TNA %s · TEA %s\n", rate_str(y.daily), rate_str(y.monthly), rate_str(y.tna), rate_str(y.tea));
            printf("    %sESTIMADO: %s por día · %s por mes · %s sin registrar desde el último interés%s\n", C_DIM,
                   money_str(y.est_daily, cur), money_str(y.est_monthly, cur), money_str(y.est_pending, cur), C_RESET);
        }
        else puts("    Sin tasa: rendimiento cero.");
        printf("    REAL: %s recibidos (%s este mes) · el saldo cambió %s en 30 días\n", money_str(y.received, cur),
               money_str(y.received_month, cur), money_str(y.change_30, cur));
    }
    if (interest_accumulated(&total) || yield_daily_total(&daily)) con_error();
    else printf("\n  Total recibido: %s · estimado por día: %s\n", money_str(total, BASE_CURRENCY), money_str(daily, BASE_CURRENCY));
    free(list);
}

static void set_rate(void)
{
    static const char *const types[] = {"TNA (tasa nominal anual)", "TEA (tasa efectiva anual)", "Mensual", "Diaria"};
    static const char *const codes[] = {"TNA", "TEA", "mensual", "diaria"};
    Account a;
    int t;
    int64_t ppm;
    Ymd from;
    con_title("Cargar tasa de una cuenta");
    if (pick_account("Cuenta", NULL, &a) && ask_choice("Tipo de tasa", types, 4, 0, &t) && ask_rate("Tasa en % (0 = deja de rendir)", &ppm) &&
            ask_date("Vale desde dd/mm/aaaa [hoy]", from))
        con_result(yield_set_rate(a.id, ppm, codes[t], from), "Tasa guardada. Las anteriores quedan en el historial.");
}

static void add_interest(void)
{
    Tx t = {.type = "interes", .category = "Rendimiento"};
    Account a;
    con_title("Registrar interés recibido (dinero real)");
    if (!pick_account("Cuenta", NULL, &a) || !ask_money("Importe recibido", &t.amount) || !ask_datetime(t.datetime) ||
            !ask_text("Observaciones (opcional)", t.notes, sizeof t.notes, 0))
        return;
    strcpy(t.description, "Interés recibido");
    t.account_id = a.id;
    con_result(tx_add(&t), "Interés registrado.");
}

static void rate_history(void)
{
    Account a;
    InterestRate *list;
    int n;
    if (!pick_account("Cuenta", NULL, &a)) return;
    if (interest_rate_list(a.id, &list, &n)) con_error();
    else for (int i = 0; i < n; i++) printf("  Desde el %s: %s %s\n", ymd_human(list[i].valid_from), rate_str(list[i].rate), list[i].type);
    if (n == 0) puts("  Sin tasas cargadas.");
    free(list);
}

static void interest_history(void)
{
    Tx *list;
    int n;
    if (tx_list(&(TxFilter)
{
    .type = "interes"
}, &list, &n)) con_error();
    else print_movements(list, n);
    free(list);
}

void yields_menu(void)
{
    static const MenuItem items[] = {{"Cargar tasa de una cuenta", set_rate}, {"Registrar interés recibido", add_interest},
        {"Historial de intereses recibidos", interest_history}, {"Historial de tasas", rate_history}
    };
    con_menu("Rendimientos", items, 4, summary, "Volver");
}
