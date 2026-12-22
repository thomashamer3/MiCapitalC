#ifndef MODULES_H
#define MODULES_H
#include "../repositories/accounts_repo.h"
#include "../repositories/goals_repo.h"
#include "../repositories/tx_repo.h"

/* Pantallas principales */
void dashboard_show(void);
void incomes_menu(void);
void movements_menu(void);
void accounts_menu(void);
void goals_menu(void);
void yields_menu(void);
void projections_menu(void);
void stats_menu(void);
void quotes_menu(void);
void planning_menu(void);
void backups_menu(void);

/* Piezas compartidas */
int pick_account(const char *label, const char *currency, Account *out); /* currency NULL = todas */
int pick_goal(const char *label, int include_closed, Goal *out);
int pick_movement(Tx *out);
void print_movements(const Tx *list, int n);
int confirm_spending(const Account *a, int64_t amount); /* avisa si falta saldo o toca lo apartado; 1 = seguir */
const char *type_label(const char *type);
void warn_missing_rates(int missing);
void print_reminders(int days_ahead);
#endif
