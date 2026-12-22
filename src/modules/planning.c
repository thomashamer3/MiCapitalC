#include "modules.h"
#include "../repositories/misc_repo.h"
#include "../services/account_service.h"
#include "../services/planning_service.h"
#include "../utils/console.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>

/* --- Recordatorios --- */
static const char *const KINDS[] = {"Sueldo esperado", "Pago o vencimiento", "Objetivo", "Revisión de ahorros", "Otro"};
static const char *const KIND_CODES[] = {"sueldo", "pago", "objetivo", "revision", "otro"};

static const char *kind_label(const char *code)
{
    for (int i = 0; i < 5; i++) if (!strcmp(code, KIND_CODES[i])) return KINDS[i];
    return code;
}

static void print_reminder(const Reminder *r)
{
    Ymd today;
    ymd_today(today);
    int late = strcmp(r->due_date, today) < 0;
    printf("  %s%lld. %s  %s: %s%s", late ? C_RED : "", (long long)r->id, ymd_human(r->due_date), kind_label(r->kind), r->title, C_RESET);
    if (r->amount) printf(" %s", money_str(r->amount, BASE_CURRENCY));
    if (strcmp(r->recurrence, "no")) printf(" (%s)", r->recurrence);
    puts(late ? " VENCIDO" : "");
}

void print_reminders(int days_ahead)
{
    Reminder *list;
    Goal *goals;
    Ymd today, to;
    int n, printed = 0;
    ymd_today(today);
    ymd_from_number(ymd_number(today) + days_ahead, to);
    if (reminder_list("0000-00-00", to, &list, &n))
    {
        con_error();
        return;
    }
    if (n) printf("\n  Recordatorios\n");
    for (int i = 0; i < n; i++) print_reminder(&list[i]);
    printed = n;
    free(list);
    if (goal_list(&goals, &n, 0))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
    {
        /* Objetivos próximos a cumplirse: 90 % o más, o con fecha dentro del plazo. */
        int close = goals[i].saved >= goals[i].target / 10 * 9, due = *goals[i].desired_date && strcmp(goals[i].desired_date, to) <= 0;
        if (!close && !due) continue;
        if (!printed++) printf("\n  Recordatorios\n");
        printf("  Objetivo: %s %s%s\n", goals[i].name, close ? "está por cumplirse" : "tiene fecha ", close ? "" : ymd_human(goals[i].desired_date));
    }
    free(goals);
}

static void list_reminders(void)
{
    Reminder *list;
    int n;
    if (reminder_list("0000-00-00", "9999-99-99", &list, &n))
    {
        con_error();
        return;
    }
    if (n == 0) puts("  Sin recordatorios.");
    for (int i = 0; i < n; i++) print_reminder(&list[i]);
    free(list);
}

static void add_reminder(void)
{
    static const char *const repeats[] = {"No se repite", "Cada mes", "Cada año"};
    static const char *const codes[] = {"no", "mensual", "anual"};
    Reminder r = {0};
    int k, c;
    con_title("Nuevo recordatorio");
    if (!ask_choice("Tipo", KINDS, 5, 1, &k) || !ask_text("Título", r.title, sizeof r.title, 1) || !ask_date("Fecha dd/mm/aaaa [hoy]", r.due_date) ||
            !ask_money_optional("Importe en pesos (opcional)", &r.amount) || !ask_choice("Repetición", repeats, 3, 0, &c))
        return;
    strcpy(r.kind, KIND_CODES[k]);
    strcpy(r.recurrence, codes[c]);
    con_result(reminder_create(&r), "Recordatorio guardado.");
}

static void done_reminder(void)
{
    int id;
    list_reminders();
    if (ask_int("Número", 1, 2000000000, -1, &id)) con_result(reminder_complete(id), "Hecho. Si se repite, pasó a la próxima fecha.");
}

static void stop_reminder(void)
{
    int id;
    Reminder r;
    Iso now;
    list_reminders();
    if (!ask_int("Número", 1, 2000000000, -1, &id)) return;
    iso_now(now);
    con_result(reminder_get(id, &r) || reminder_set(id, r.due_date, now) ? -1 : 0, "El recordatorio no se repetirá más.");
}

static void reminders(void)
{
    static const MenuItem items[] = {{"Nuevo recordatorio", add_reminder}, {"Marcar como hecho", done_reminder}, {"Dejar de repetir", stop_reminder}};
    con_menu("Recordatorios", items, 3, list_reminders, "Volver");
}

/* --- Calendario --- */
static void calendar(void)
{
    Ym ym;
    Ymd first, last;
    Tx *tx = NULL;
    Reminder *rem = NULL;
    Goal *goals = NULL;
    int nt = 0, nr = 0, ng = 0, empty = 1;
    con_title("Calendario financiero");
    if (!ask_month("Mes mm/aaaa [este mes]", ym)) return;
    snprintf(first, sizeof first, "%s-01", ym);
    snprintf(last, sizeof last, "%.7s-%02u", ym, ym_days(ym) % 100u);
    if (tx_list(&(TxFilter)
{
    .month = ym
}, &tx, &nt) || reminder_list(first, last, &rem, &nr) || goal_list(&goals, &ng, 0)) con_error();
    else for (int d = 1; d <= ym_days(ym); d++)
        {
            Ymd day;
            int shown = 0;
            snprintf(day, sizeof day, "%.7s-%02u", ym, d % 100u);
#define DAY_TITLE() do { if (!shown++) printf("\n  %s%s%s\n", C_BOLD, ymd_human(day), C_RESET); empty = 0; } while (0)
            for (int i = nt - 1; i >= 0; i--)
            {
                if (strncmp(tx[i].datetime, day, 10)) continue;
                DAY_TITLE();
                printf("    %.5s  %s%s%s %s · %s\n", tx[i].datetime + 11, tx[i].amount < 0 ? C_RED : C_GREEN, money_str(tx[i].amount, tx[i].currency),
                       C_RESET, type_label(tx[i].type), tx[i].description);
            }
            for (int i = 0; i < nr; i++)
            {
                if (strcmp(rem[i].due_date, day)) continue;
                DAY_TITLE();
                printf("    %sprevisto%s  %s: %s %s\n", C_YELLOW, C_RESET, kind_label(rem[i].kind), rem[i].title, rem[i].amount ? money_str(rem[i].amount, BASE_CURRENCY) : "");
            }
            for (int i = 0; i < ng; i++)
            {
                if (strcmp(goals[i].desired_date, day)) continue;
                DAY_TITLE();
                printf("    %sprevisto%s  Compra deseada: %s %s\n", C_YELLOW, C_RESET, goals[i].name, money_str(goals[i].target, goals[i].currency));
            }
        }
    if (empty) puts("  Nada en ese mes.");
    free(tx);
    free(rem);
    free(goals);
}

/* --- Fondo de emergencia --- */
static void emergency(void)
{
    EmergencyFund e;
    Account a;
    int months;
    int64_t expense = 0;
    con_title("Fondo de emergencia");
    if (emergency_load(&e))
    {
        con_error();
        return;
    }
    if (e.configured)
    {
        printf("  %d meses de gastos de %s = %s\n  Guardado en %s: %s ", e.months, money_str(e.monthly_expense, BASE_CURRENCY),
               money_str(e.target, BASE_CURRENCY), e.account, money_str(e.current, BASE_CURRENCY));
        con_bar(e.current, e.target, 20);
        putchar('\n');
        if (e.target == 0) con_warn("Todavía no hay gastos para calcular la meta.");
        else if (e.missing) printf("  Faltan %s\n", money_str(e.missing, BASE_CURRENCY));
        else con_ok("Fondo completo.");
    }
    else puts("  Todavía no lo configuraste.");
    if (!ask_yes("¿Configurarlo?") || !ask_int("Meses de gastos a cubrir", 1, 60, 3, &months) || !pick_account("Cuenta donde lo guardás", NULL, &a) ||
            !ask_money_optional("Gasto mensual en pesos [promedio real]", &expense))
        return;
    con_result(emergency_configure(months, a.id, expense), "Fondo configurado.");
}

/* --- Historial patrimonial --- */
static void show_wealth(const char *label, const char *ymd)
{
    Portfolio p;
    Iso end;
    if (ymd_end_iso(ymd, end) || portfolio_load(&p, end))
    {
        con_error();
        return;
    }
    printf("  ");
    con_cell(label, 26);
    con_cell(ymd_human(ymd), 11);
    printf("%s%s\n", money_str(p.total, BASE_CURRENCY), p.missing ? " (faltan cotizaciones de esa fecha)" : "");
    portfolio_free(&p);
}

static void wealth_history(void)
{
    Ymd today, day, first;
    con_title("Historial patrimonial");
    ymd_today(today);
    show_wealth("Hoy", today);
    ymd_from_number(ymd_number(today) - 30, day);
    show_wealth("Hace un mes (30 días)", day);
    ymd_from_number(ymd_number(today) - 183, day);
    show_wealth("Hace seis meses", day);
    if (tx_first_date(first) == 0 && *first) show_wealth("Al empezar", first);
    if (!ask_date_optional("Otra fecha dd/mm/aaaa (vacío = seguir)", day) || !*day) return;
    if (strcmp(day, today) > 0)
    {
        con_warn("Para el futuro usá Proyecciones.");
        return;
    }
    show_wealth("Ese día", day);
}

static void snapshots(void)
{
    Snapshot *list;
    int n;
    con_title("Fotografías de saldos");
    puts("  Se toma una por día al abrir el programa. Sirven para comparar, no reemplazan al historial.");
    if (ask_yes("¿Tomar una ahora?")) con_result(snapshot_take(), "Fotografía guardada.");
    if (snapshot_list(30, &list, &n))
    {
        con_error();
        return;
    }
    for (int i = 0; i < n; i++)
    {
        int64_t epoch, now_value;
        if (iso_epoch(list[i].datetime, &epoch) || account_balance(list[i].account_id, epoch, &now_value))
        {
            con_error();
            break;
        }
        printf("  %s  ", iso_human(list[i].datetime));
        con_cell(list[i].account, 22);
        printf("%s%s\n", money_str(list[i].balance, list[i].currency),
               now_value == list[i].balance ? "  coincide" : "  cambió por movimientos cargados o anulados después");
    }
    free(list);
}

/* --- Diario --- */
static void add_note(void)
{
    JournalEntry e = {0};
    Goal g;
    Tx t;
    con_title("Nueva nota");
    if (!ask_text("Tema (opcional)", e.topic, sizeof e.topic, 0) || !ask_text("Nota", e.text, sizeof e.text, 1)) return;
    if (ask_yes("¿Relacionarla con un objetivo?") && pick_goal("Objetivo", 1, &g)) e.goal_id = g.id;
    if (!con_eof() && ask_yes("¿Relacionarla con un movimiento?") && pick_movement(&t)) e.transaction_id = t.id;
    iso_now(e.datetime);
    con_result(journal_insert(&e), "Nota guardada.");
}

static void read_notes(void)
{
    char search[64];
    JournalEntry *list;
    int n;
    if (!ask_text("Buscar (vacío = todas)", search, sizeof search, 0)) return;
    if (journal_list(search, 50, &list, &n))
    {
        con_error();
        return;
    }
    if (n == 0) puts("  Sin notas.");
    for (int i = 0; i < n; i++)
    {
        Goal g;
        printf("  %s%s%s%s%s", C_BOLD, iso_human(list[i].datetime), *list[i].topic ? " · " : "", list[i].topic, C_RESET);
        if (list[i].goal_id && goal_get(list[i].goal_id, &g) == 0) printf(" (objetivo: %s)", g.name);
        if (list[i].transaction_id) printf(" (movimiento %lld)", (long long)list[i].transaction_id);
        printf("\n    %s\n", list[i].text);
    }
    free(list);
}

static void journal(void)
{
    static const MenuItem items[] = {{"Nueva nota", add_note}, {"Leer o buscar notas", read_notes}};
    con_menu("Diario financiero", items, 2, NULL, "Volver");
}

void planning_menu(void)
{
    static const MenuItem items[] = {{"Calendario financiero", calendar}, {"Fondo de emergencia", emergency},
        {"Historial patrimonial", wealth_history}, {"Fotografías de saldos", snapshots},
        {"Recordatorios", reminders}, {"Diario financiero", journal}
    };
    con_menu("Planificación", items, 6, NULL, "Volver");
}
