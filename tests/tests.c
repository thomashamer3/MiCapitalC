#include "../src/api/quotes_api.h"
#include "../src/database/db.h"
#include "../src/database/db_backup.h"
#include "../src/repositories/misc_repo.h"
#include "../src/repositories/rates_repo.h"
#include "../src/services/account_service.h"
#include "../src/services/backup_service.h"
#include "../src/services/goals_service.h"
#include "../src/services/planning_service.h"
#include "../src/services/projection_service.h"
#include "../src/services/quotes_service.h"
#include "../src/services/stats_service.h"
#include "../src/services/tx_service.h"
#include "../src/services/yield_service.h"
#include "../src/utils/money.h"
#include "../src/utils/util.h"
#include "../third_party/unity/unity.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DB_FILE "prueba-micapital.db"
#define OK(x) TEST_ASSERT_EQUAL_INT_MESSAGE(0, (x), err_msg())
#define FAILS(x) TEST_ASSERT_EQUAL_INT(-1, (x))
#define MONEY(expected, actual) TEST_ASSERT_EQUAL_INT64((expected) * INT64_C(100), (actual))

static Iso now;
static int64_t bank, wallet, savings;

static int64_t new_account(const char *name, const char *currency, int64_t pesos, int available)
{
    Account a = {.type = "banco", .available = available, .initial_balance = pesos * 100};
    strcpy(a.name, name);
    strcpy(a.currency, currency);
    OK(iso_make(2020, 1, 1, 0, 0, 0, a.created_at));
    OK(account_create(&a));
    return a.id;
}

static int64_t add(const char *type, int64_t account, int64_t pesos, const char *iso)
{
    Tx t = {.account_id = account, .amount = pesos * 100};
    strcpy(t.type, type);
    strcpy(t.datetime, iso);
    OK(tx_add(&t));
    return t.id;
}

static int64_t balance(int64_t account)
{
    int64_t v;
    OK(account_balance(account, INT64_MAX, &v));
    return v;
}

static int64_t wealth(int64_t *available)
{
    Portfolio p;
    OK(portfolio_load(&p, NULL));
    int64_t v = p.total;
    TEST_ASSERT_EQUAL_INT64(p.total, p.available + p.saved);
    if (available) *available = p.available;
    portfolio_free(&p);
    return v;
}

static int64_t count(const char *table)
{
    char sql[64];
    int64_t v;
    snprintf(sql, sizeof sql, "SELECT count(*) FROM %s", table);
    OK(db_i64(&v, sql, ""));
    return v;
}

static int64_t new_goal(int64_t pesos)
{
    Goal g = {.name = "Auriculares", .currency = "ARS", .priority = 2, .target = pesos * 100};
    OK(goal_create(&g));
    return g.id;
}

void setUp(void)
{
    remove(DB_FILE);
    OK(db_open(DB_FILE));
    iso_now(now);
    bank = new_account("Banco", "ARS", 1000, 1);
    wallet = new_account("Billetera", "ARS", 0, 1);
    savings = new_account("Plazo fijo", "ARS", 500, 0);
}

void tearDown(void)
{
    db_close();
    remove(DB_FILE);
}

static void test_money_parse(void)
{
    int64_t v;
    OK(money_parse("150.000,50", &v)); TEST_ASSERT_EQUAL_INT64(15000050, v);
    OK(money_parse("150000", &v)); TEST_ASSERT_EQUAL_INT64(15000000, v);
    OK(money_parse("$ 1.234", &v)); TEST_ASSERT_EQUAL_INT64(123400, v);
    OK(money_parse("0,5", &v)); TEST_ASSERT_EQUAL_INT64(50, v);
    OK(money_parse_signed("-$ 10", &v)); TEST_ASSERT_EQUAL_INT64(-1000, v);
    const char *bad[] = {"", "abc", "1.5", "12.34", "1,234.50", "1,234", "1,", "1.2345", "0", "-5", "1..000", ".500", "1 2x",
                         "99999999999999999999", "9223372036854775807"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) TEST_ASSERT_EQUAL_INT_MESSAGE(-1, money_parse(bad[i], &v), bad[i]);
    TEST_ASSERT_EQUAL_STRING("-$ 1.234.567,05", money_str(-123456705, "ARS"));
    TEST_ASSERT_EQUAL_STRING("US$ 0,00", money_str(0, "USD"));
    OK(rate_parse("35,5", &v)); TEST_ASSERT_EQUAL_INT64(355000, v);
    OK(fx_parse("1480,5", &v)); TEST_ASSERT_EQUAL_INT64(1480500000, v);
    OK(money_convert(10050, 1480500000, &v)); TEST_ASSERT_EQUAL_INT64(14879025, v);
    FAILS(money_convert(MONEY_MAX, 1480500000, &v));
}

static void test_dates(void)
{
    Iso iso;
    Ymd d;
    Ym ym;
    int64_t a, b;
    OK(iso_epoch("2026-12-02T14:35:00-03:00", &a));
    OK(iso_epoch("2026-12-02T17:35:00.123Z", &b));
    TEST_ASSERT_EQUAL_INT64(a, b);
    FAILS(iso_epoch("2026-02-30T10:00:00Z", &a));
    FAILS(iso_epoch("2026-12-02T14:35:00", &a));
    FAILS(ymd_from_user("31/02/2026", d));
    FAILS(ymd_from_user("2026-01-01", d));
    OK(ymd_from_user("02/12/2026", d)); TEST_ASSERT_EQUAL_STRING("2026-12-02", d);
    FAILS(iso_from_user("02/12/2025", "25:00", iso));
    OK(iso_from_user("02/12/2025", "14:35", iso));
    TEST_ASSERT_EQUAL_STRING("02/12/2025 14:35", iso_human(iso));
    TEST_ASSERT_EQUAL_INT(25, (int)strlen(iso));
    ym_add("2026-12", 1, ym); TEST_ASSERT_EQUAL_STRING("2027-01", ym);
    ym_add("2026-01", -1, ym); TEST_ASSERT_EQUAL_STRING("2025-12", ym);
    ymd_add_months("2027-01-31", 1, 31, d); TEST_ASSERT_EQUAL_STRING("2027-02-28", d);
    ymd_add_months(d, 1, 31, d); TEST_ASSERT_EQUAL_STRING("2027-03-31", d);
    TEST_ASSERT_EQUAL_INT(29, ym_days("2028-02"));
    ymd_from_number(ymd_number("2026-12-02"), d); TEST_ASSERT_EQUAL_STRING("2026-12-02", d);
}

static void test_migration_is_repeatable(void)
{
    char path[512];
    db_close();
    OK(db_open(DB_FILE));
    TEST_ASSERT_EQUAL_INT64(3, count("accounts"));
    OK(db_run("PRAGMA user_version=99", ""));
    db_close();
    FAILS(db_open(DB_FILE)); /* base de una versión más nueva */
    snprintf(path, sizeof path, "%s", DB_FILE);
    remove(path);
    OK(db_open(DB_FILE));
}

static void test_foreign_database_is_rejected(void)
{
    OK(db_run("PRAGMA application_id=5", ""));
    db_close();
    FAILS(db_open(DB_FILE));
    remove(DB_FILE);
    OK(db_open(DB_FILE));
}

static void test_income_and_expense(void)
{
    Ym month;
    MonthStats s;
    Tx t = {.account_id = bank, .amount = 85000, .type = "ingreso", .category = "Sueldo mensual", .period = "2026-11", .employer = "ACME"};
    strcpy(t.datetime, now);
    OK(tx_add(&t));
    add("gasto", bank, 250, now);
    MONEY(1600, balance(bank));
    ym_now(month);
    OK(month_stats(month, &s));
    MONEY(850, s.income); MONEY(250, s.expense); MONEY(600, s.net);
    TEST_ASSERT_EQUAL_INT64(705882, s.saving_rate);
    Tx back;
    OK(tx_get(t.id, &back));
    TEST_ASSERT_EQUAL_STRING("2026-11", back.period);
    TEST_ASSERT_EQUAL_STRING("ACME", back.employer);
}

static void test_transfer_is_not_income_nor_expense(void)
{
    Ym month;
    MonthStats s;
    int64_t before = wealth(NULL);
    OK(transfer_add(bank, wallet, 30000, 30000, now, "paso"));
    MONEY(700, balance(bank)); MONEY(300, balance(wallet));
    TEST_ASSERT_EQUAL_INT64(before, wealth(NULL));
    ym_now(month);
    OK(month_stats(month, &s));
    TEST_ASSERT_EQUAL_INT64(0, s.income); TEST_ASSERT_EQUAL_INT64(0, s.expense);
    FAILS(transfer_add(bank, bank, 100, 100, now, ""));
    FAILS(transfer_add(bank, wallet, 100, 200, now, "")); /* misma moneda, importes distintos */
    /* Se anulan las dos patas juntas. */
    OK(tx_void(1, "error"));
    MONEY(1000, balance(bank)); MONEY(0, balance(wallet));
    FAILS(tx_void(2, "otra vez"));
    /* De disponible a ahorro queda como aporte; al revés, como retiro. */
    OK(transfer_add(bank, savings, 100, 100, now, ""));
    OK(transfer_add(savings, bank, 100, 100, now, ""));
    Tx x;
    OK(tx_get(3, &x)); TEST_ASSERT_EQUAL_STRING("aporte", x.type);
    OK(tx_get(5, &x)); TEST_ASSERT_EQUAL_STRING("retiro", x.type);
}

static void test_failed_transfer_leaves_nothing(void)
{
    Account a;
    OK(account_get(wallet, &a));
    a.archived = 1;
    OK(account_update(&a));
    FAILS(transfer_add(bank, wallet, 100, 100, now, "")); /* falla en la segunda pata */
    TEST_ASSERT_EQUAL_INT64(0, count("transactions"));
    MONEY(1000, balance(bank));
}

static void test_history_is_protected(void)
{
    int64_t id = add("gasto", bank, 10, now);
    FAILS(db_run("DELETE FROM transactions WHERE id=?", "l", id));
    FAILS(db_run("UPDATE transactions SET amount=-1 WHERE id=?", "l", id));
    FAILS(tx_void(id, ""));
    OK(tx_void(id, "duplicado"));
    FAILS(tx_void(id, "duplicado"));
    FAILS(db_run("UPDATE transactions SET voided_at=NULL WHERE id=?", "l", id));
    MONEY(1000, balance(bank));
    TEST_ASSERT_EQUAL_INT64(1, count("transactions"));
}

static void test_correction(void)
{
    Tx t;
    int64_t id = add("gasto", bank, 10, now);
    OK(tx_get(id, &t));
    t.amount = -2500;
    OK(tx_correct(id, &t, "importe mal"));
    MONEY(975, balance(bank));
    TEST_ASSERT_EQUAL_INT64(id, t.corrects_id);
    OK(tx_get(id, &t));
    TEST_ASSERT_EQUAL_STRING("importe mal", t.void_reason);
    FAILS(tx_correct(id, &t, "otra"));
}

static void test_no_future_and_no_before_opening(void)
{
    Tx t = {.account_id = bank, .amount = 100, .type = "ingreso", .datetime = "2999-01-01T00:00:00Z"};
    FAILS(tx_add(&t));
    strcpy(t.datetime, "2019-01-01T00:00:00Z");
    FAILS(tx_add(&t));
    strcpy(t.datetime, "no es fecha");
    FAILS(tx_add(&t));
    TEST_ASSERT_EQUAL_INT64(0, count("transactions"));
}

static void test_balance_at_any_date(void)
{
    int64_t e, v;
    add("ingreso", bank, 100, "2024-03-10T10:00:00-03:00");
    add("ingreso", bank, 50, "2024-03-10T23:30:00-03:00");
    OK(iso_epoch("2019-12-31T00:00:00Z", &e)); OK(account_balance(bank, e, &v)); MONEY(0, v);
    OK(iso_epoch("2024-03-10T12:00:00-03:00", &e)); OK(account_balance(bank, e, &v)); MONEY(1100, v);
    OK(iso_epoch("2024-03-11T02:30:00Z", &e)); OK(account_balance(bank, e, &v)); MONEY(1150, v);
}

static void test_goal_never_creates_money(void)
{
    int64_t goal = new_goal(400), before = wealth(NULL), avail_before, avail;
    Goal g;
    wealth(&avail_before);
    OK(goal_contribute(goal, bank, bank, 15000, now)); /* misma cuenta */
    OK(goal_get(goal, &g));
    MONEY(150, g.saved); TEST_ASSERT_EQUAL_STRING("ahorrando", g.status);
    TEST_ASSERT_EQUAL_INT64(before, wealth(&avail));
    MONEY(150, avail_before - avail);
    OK(goal_contribute(goal, bank, savings, 25000, now)); /* a otra cuenta */
    OK(goal_get(goal, &g));
    TEST_ASSERT_EQUAL_STRING("listo", g.status);
    TEST_ASSERT_EQUAL_INT64(before, wealth(NULL));
    FAILS(goal_contribute(goal, bank, bank, 60100, now)); /* quedan 600 sin apartar */
    FAILS(goal_withdraw(goal, bank, bank, 15100, now));
    OK(goal_withdraw(goal, bank, wallet, 5000, now));
    OK(goal_get(goal, &g));
    MONEY(350, g.saved); TEST_ASSERT_EQUAL_STRING("ahorrando", g.status);
    MONEY(50, balance(wallet));
    TEST_ASSERT_EQUAL_INT64(before, wealth(NULL));
}

static void test_void_contribution(void)
{
    int64_t goal = new_goal(400);
    Goal g;
    OK(goal_contribute(goal, bank, bank, 10000, now)); /* movimientos 1 y 2 */
    OK(goal_withdraw(goal, bank, bank, 4000, now));    /* movimientos 3 y 4 */
    FAILS(tx_void(1, "error"));                        /* ya se retiró una parte */
    OK(goal_get(goal, &g)); MONEY(60, g.saved);
    OK(tx_void(3, "error"));
    OK(tx_void(2, "error"));
    OK(goal_get(goal, &g));
    MONEY(0, g.saved); TEST_ASSERT_EQUAL_STRING("quiero", g.status);
    MONEY(1000, balance(bank));
}

static void test_buy_goal(void)
{
    int64_t goal = new_goal(400), other = new_goal(700), avail;
    Goal g;
    OK(goal_contribute(goal, bank, bank, 40000, now));
    OK(goal_contribute(other, bank, bank, 50000, now));
    FAILS(goal_buy(goal, bank, 50100, now)); /* usaría lo apartado para el otro */
    OK(goal_buy(goal, bank, 45000, now));
    OK(goal_get(goal, &g)); TEST_ASSERT_EQUAL_STRING("comprado", g.status);
    MONEY(1050, wealth(&avail)); MONEY(50, avail);
    FAILS(goal_contribute(goal, bank, bank, 100, now));
    Tx *list;
    int n;
    OK(tx_list(&(TxFilter){.type = "gasto"}, &list, &n));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT64(goal, list[0].goal_id);
    /* Corregir el precio no reabre el objetivo; anular la compra sí. */
    Tx fixed = list[0];
    fixed.amount = -44000;
    OK(tx_correct(list[0].id, &fixed, "precio"));
    OK(goal_get(goal, &g)); TEST_ASSERT_EQUAL_STRING("comprado", g.status);
    OK(tx_void(fixed.id, "devolución"));
    OK(goal_get(goal, &g)); TEST_ASSERT_EQUAL_STRING("listo", g.status);
    MONEY(1500, wealth(&avail)); MONEY(100, avail);
    free(list);
    OK(goal_discard(goal));
    wealth(&avail); MONEY(500, avail);
    OK(goal_reopen(goal));
    OK(goal_get(goal, &g)); TEST_ASSERT_EQUAL_STRING("listo", g.status);
}

static void test_goal_days(void)
{
    TEST_ASSERT_EQUAL_INT64(0, goal_days_left(0, 100));
    TEST_ASSERT_EQUAL_INT64(-1, goal_days_left(100, 0));
    TEST_ASSERT_EQUAL_INT64(365, goal_days_left(1200, 100));
}

static void test_foreign_currency(void)
{
    Portfolio p;
    new_account("Dólares", "USD", 10, 0);
    OK(portfolio_load(&p, NULL));
    TEST_ASSERT_EQUAL_INT(1, p.missing);
    MONEY(1500, p.total);
    portfolio_free(&p);
    ExchangeRate r = {.base = "USD", .quote = "ARS", .source = "oficial", .rate = 1400000000, .sell = 1450000000, .datetime = "2024-01-01T00:00:00Z"};
    OK(exchange_rate_add(&r));
    OK(exchange_rate_add(&r)); /* repetida: no se duplica */
    TEST_ASSERT_EQUAL_INT64(1, count("exchange_rates"));
    MONEY(15500, wealth(NULL));
    OK(quote_add_manual("USD", 1500000000, 1500000000));
    MONEY(15500, wealth(NULL)); /* manda la fuente elegida */
    OK(setting_set("fuente_dolar", "manual"));
    MONEY(16500, wealth(NULL));
    OK(portfolio_load(&p, "2023-01-01T00:00:00Z")); /* todavía no había cotización */
    TEST_ASSERT_EQUAL_INT(1, p.missing);
    portfolio_free(&p);
    FAILS(quote_add_manual("ARS", 1000000, 1000000));
}

static void test_rates(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.001, rate_daily_factor(365000, "TNA"));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.5, pow(1 + rate_daily_factor(500000, "TEA"), 365));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0005, rate_daily_factor(500, "diaria"));
    YieldInfo y;
    Account a;
    OK(account_get(savings, &a));
    OK(yield_info(&a, &y));
    TEST_ASSERT_EQUAL_INT(0, y.has_rate); /* sin tasa rinde cero */
    OK(yield_set_rate(savings, 365000, "TNA", "2024-01-01"));
    int64_t v;
    OK(yield_estimate(&a, "2024-01-01", "2024-01-03", &v));
    TEST_ASSERT_EQUAL_INT64(100, v); /* 500 * 0,1 % * 2 días, compuesto */
    OK(yield_estimate(&a, "2023-12-30", "2024-01-01", &v));
    TEST_ASSERT_EQUAL_INT64(0, v); /* la tasa todavía no valía */
    OK(yield_set_rate(savings, 500000, "TEA", "2025-01-01"));
    OK(yield_info(&a, &y));
    TEST_ASSERT_EQUAL_STRING("TEA", y.type);
    TEST_ASSERT_INT64_WITHIN(2, 500000, y.tea);
    TEST_ASSERT_EQUAL_INT64(0, y.received);
    add("interes", savings, 7, now);
    OK(yield_info(&a, &y));
    MONEY(7, y.received);
    MONEY(7, y.change_30);
    OK(interest_accumulated(&v));
    MONEY(7, v);
}

static void test_projection_only_reads(void)
{
    ProjectionResult r, plain;
    OK(yield_set_rate(savings, 365000, "TNA", "2024-01-01"));
    int64_t tx = count("transactions"), before = wealth(NULL);
    OK(project(&(ProjectionInput){.months = 12, .monthly_saving = 10000}, &r));
    MONEY(1500, r.start);
    TEST_ASSERT_INT64_WITHIN(5, 18250, r.interest); /* 500 * 0,1 % * 365 sin reinvertir */
    TEST_ASSERT_EQUAL_INT64(150000 + 120000 + r.interest, r.end);
    OK(project(&(ProjectionInput){.months = 12, .reinvest = 1}, &plain));
    TEST_ASSERT_TRUE(plain.interest > r.interest);
    OK(project(&(ProjectionInput){.months = 6, .purchase = 30000}, &r));
    TEST_ASSERT_EQUAL_INT64(150000 - 30000 + r.interest, r.end);
    FAILS(project(&(ProjectionInput){.months = 0}, &r));
    TEST_ASSERT_EQUAL_INT64(tx, count("transactions"));
    TEST_ASSERT_EQUAL_INT64(before, wealth(NULL));
}

static void test_emergency_and_purchase(void)
{
    PurchaseCheck c;
    EmergencyFund e;
    OK(purchase_check(90000, &c));
    TEST_ASSERT_EQUAL_INT(BUY_OK, c.verdict);
    MONEY(600, c.total_after);
    TEST_ASSERT_EQUAL_INT64(600000, c.of_total);
    TEST_ASSERT_EQUAL_INT64(-1, c.recovery_days);
    OK(emergency_configure(3, bank, 10000));
    OK(emergency_load(&e));
    MONEY(300, e.target); MONEY(0, e.missing);
    OK(purchase_check(90000, &c));
    TEST_ASSERT_EQUAL_INT(BUY_USES_EMERGENCY, c.verdict);
    MONEY(700, c.spendable);
    OK(purchase_check(120000, &c)); TEST_ASSERT_EQUAL_INT(BUY_USES_SAVINGS, c.verdict);
    OK(purchase_check(160000, &c)); TEST_ASSERT_EQUAL_INT(BUY_IMPOSSIBLE, c.verdict);
    FAILS(purchase_check(0, &c));
}

static void test_capacity_uses_full_months(void)
{
    Ym now_ym, last;
    Iso iso;
    Capacity c;
    ym_now(now_ym);
    ym_add(now_ym, -1, last);
    snprintf(iso, sizeof iso, "%.7s-10T12:00:00-03:00", last);
    add("ingreso", bank, 1000, iso);
    add("gasto", bank, 400, iso);
    add("gasto", bank, 999, now); /* el mes en curso no cuenta */
    OK(capacity_load(&c));
    TEST_ASSERT_EQUAL_INT(1, c.months);
    MONEY(600, c.net);
}

static void test_reminders(void)
{
    Reminder r = {.title = "Alquiler", .kind = "pago", .recurrence = "mensual", .due_date = "2027-01-31"};
    OK(reminder_create(&r));
    OK(reminder_complete(1));
    OK(reminder_get(1, &r)); TEST_ASSERT_EQUAL_STRING("2027-02-28", r.due_date);
    OK(reminder_complete(1));
    OK(reminder_get(1, &r)); TEST_ASSERT_EQUAL_STRING("2027-03-31", r.due_date);
    strcpy(r.recurrence, "no");
    OK(reminder_create(&r));
    OK(reminder_complete(2));
    FAILS(reminder_complete(2));
}

static void test_inflation(void)
{
    int64_t ppm;
    int found, needed;
    OK(inflation_add_manual("2026-02", 100000));
    OK(inflation_add_manual("2026-03", 100000));
    OK(inflation_between("2026-01", "2026-04", &ppm, &found, &needed));
    TEST_ASSERT_EQUAL_INT64(210000, ppm);
    TEST_ASSERT_EQUAL_INT(2, found); TEST_ASSERT_EQUAL_INT(3, needed);
}

static void test_api_parsing(void)
{
    ExchangeRate *r;
    Indicator *list;
    int n;
    OK(parse_exchange_rates("[{\"moneda\":\"USD\",\"casa\":\"bolsa\",\"compra\":1480.5,\"venta\":1490,\"fechaActualizacion\":\"2026-12-02T17:00:00.000Z\"},"
                            "{\"moneda\":\"EUR\",\"casa\":\"oficial\",\"compra\":null,\"venta\":1700},{\"moneda\":\"malo\",\"casa\":\"x\",\"compra\":1},"
                            "{\"moneda\":\"USD\",\"casa\":\"y\",\"compra\":-4},7,null]", &r, &n));
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT64(1480500000, r[0].rate);
    TEST_ASSERT_EQUAL_STRING("bolsa", r[0].source);
    int64_t got, expected;
    OK(iso_epoch(r[0].datetime, &got));
    OK(iso_epoch("2026-12-02T17:00:00Z", &expected));
    TEST_ASSERT_EQUAL_INT64(expected, got);
    TEST_ASSERT_EQUAL_INT(25, (int)strlen(r[0].datetime));
    TEST_ASSERT_EQUAL_INT64(1700000000, r[1].rate);
    for (int i = 0; i < n; i++) OK(exchange_rate_add(&r[i]));
    free(r);
    FAILS(parse_exchange_rates("{\"error\":1}", &r, &n));
    FAILS(parse_exchange_rates("<html>", &r, &n));
    FAILS(parse_exchange_rates("[]", &r, &n));
    OK(parse_indicator("[{\"fecha\":\"2026-10-31\",\"valor\":2.3},{\"fecha\":\"ayer\",\"valor\":1},{\"fecha\":\"2026-11-30\"}]", "inflacion_mensual", INFLACION_SCALE, &list, &n));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT64(23000, list[0].value);
    free(list);
    OK(parse_indicator("[{\"fecha\":\"2026-11-30\",\"valor\":0.2144}]", "tasa_depositos_30_dias", TASA_SCALE, &list, &n));
    TEST_ASSERT_EQUAL_INT64(214400, list[0].value);
    free(list);
}

static void test_backup_and_restore(void)
{
    char path[512], safety[512];
    BackupEntry *list;
    int n;
    FILE *f;
    add("ingreso", bank, 100, now);
    OK(backup_make("manual", path, sizeof path));
    FAILS(db_backup_to(path)); /* no pisa archivos */
    add("ingreso", bank, 900, now);
    MONEY(2000, balance(bank));
    OK(backup_restore(path, safety, sizeof safety));
    MONEY(1100, balance(bank));
    OK(backup_list(&list, &n));
    TEST_ASSERT_EQUAL_INT(3, n); /* manual, previa y restauración */
    free(list);
    char undo[512];
    OK(backup_restore(safety, undo, sizeof undo)); /* se puede deshacer */
    MONEY(2000, balance(bank));
    f = fopen("basura.db", "wb");
    fputs("esto no es una base", f);
    fclose(f);
    FAILS(backup_restore("basura.db", undo, sizeof undo));
    FAILS(backup_restore("no-existe.db", undo, sizeof undo));
    MONEY(2000, balance(bank));
    remove("basura.db");
    OK(backup_daily());
    OK(backup_daily()); /* una sola por día */
    OK(backup_list(&list, &n));
    int automatic = 0;
    for (int i = 0; i < n; i++) automatic += !strcmp(list[i].kind, "automatico");
    TEST_ASSERT_EQUAL_INT(1, automatic);
    for (int i = 0; i < n; i++) remove(list[i].path);
    free(list);
}

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL(f);
    char *text = calloc(1, 1 << 20);
    size_t got = fread(text, 1, (1 << 20) - 1, f);
    TEST_ASSERT_TRUE(got > 0);
    fclose(f);
    return text;
}

static void test_exports(void)
{
    char dir[512], path[640];
    Tx t = {.account_id = bank, .amount = 1234567890123, .type = "ingreso", .description = "=SUMA(1;\"2\")"};
    strcpy(t.datetime, now);
    OK(tx_add(&t));
    OK(export_csv(dir, sizeof dir));
    snprintf(path, sizeof path, "%s/movimientos_legibles.csv", dir);
    char *text = read_file(path);
    TEST_ASSERT_NOT_NULL(strstr(text, "12345678901,23"));
    TEST_ASSERT_NOT_NULL(strstr(text, "\"'=SUMA(1;\"\"2\"\")\""));
    free(text);
    OK(export_json(path, sizeof path));
    text = read_file(path);
    TEST_ASSERT_NOT_NULL(strstr(text, "1234567890123"));
    TEST_ASSERT_NOT_NULL(strstr(text, "goal_contributions"));
    free(text);
    remove(path);
}

static void test_accounts(void)
{
    Account a = {.name = "banco", .type = "banco", .currency = "ARS"};
    strcpy(a.created_at, now);
    FAILS(account_create(&a)); /* mismo nombre, sin distinguir mayúsculas */
    strcpy(a.name, "Otra");
    strcpy(a.currency, "ar1");
    FAILS(account_create(&a));
    FAILS(account_close(bank)); /* tiene saldo */
    int64_t goal = new_goal(400);
    OK(goal_contribute(goal, bank, bank, 10000, now));
    OK(adjust_to(bank, 0, "vaciar"));
    FAILS(account_close(bank)); /* sin saldo, pero con dinero apartado */
    OK(goal_withdraw(goal, bank, bank, 10000, now));
    OK(adjust_to(bank, 100000, "reponer"));
    OK(account_close(wallet));
    OK(adjust_to(bank, 95000, "recuento"));
    MONEY(950, balance(bank));
    FAILS(adjust_to(bank, 95000, "recuento"));
    OK(account_get(bank, &a));
    strcpy(a.created_at, now);
    add("gasto", bank, 1, "2024-01-01T00:00:00Z");
    FAILS(account_edit(&a)); /* dejaría movimientos antes de la apertura */
}

static void test_snapshots_and_journal(void)
{
    Snapshot *s;
    JournalEntry e = {.text = "Elegí ahorrar", .topic = "decisión"}, *list;
    int n;
    OK(snapshot_daily());
    OK(snapshot_daily());
    OK(snapshot_list(10, &s, &n));
    TEST_ASSERT_EQUAL_INT(3, n);
    free(s);
    iso_now(e.datetime);
    OK(journal_insert(&e));
    OK(journal_list("ahorrar", 10, &list, &n)); TEST_ASSERT_EQUAL_INT(1, n); free(list);
    OK(journal_list("nada", 10, &list, &n)); TEST_ASSERT_EQUAL_INT(0, n); free(list);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_money_parse);
    RUN_TEST(test_dates);
    RUN_TEST(test_migration_is_repeatable);
    RUN_TEST(test_foreign_database_is_rejected);
    RUN_TEST(test_income_and_expense);
    RUN_TEST(test_transfer_is_not_income_nor_expense);
    RUN_TEST(test_failed_transfer_leaves_nothing);
    RUN_TEST(test_history_is_protected);
    RUN_TEST(test_correction);
    RUN_TEST(test_no_future_and_no_before_opening);
    RUN_TEST(test_balance_at_any_date);
    RUN_TEST(test_goal_never_creates_money);
    RUN_TEST(test_void_contribution);
    RUN_TEST(test_buy_goal);
    RUN_TEST(test_goal_days);
    RUN_TEST(test_foreign_currency);
    RUN_TEST(test_rates);
    RUN_TEST(test_projection_only_reads);
    RUN_TEST(test_emergency_and_purchase);
    RUN_TEST(test_capacity_uses_full_months);
    RUN_TEST(test_reminders);
    RUN_TEST(test_inflation);
    RUN_TEST(test_api_parsing);
    RUN_TEST(test_backup_and_restore);
    RUN_TEST(test_exports);
    RUN_TEST(test_accounts);
    RUN_TEST(test_snapshots_and_journal);
    return UNITY_END();
}
