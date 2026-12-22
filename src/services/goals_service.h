#ifndef GOALS_SERVICE_H
#define GOALS_SERVICE_H
#include "../repositories/goals_repo.h"

int goal_is_open(const Goal *g);
int goal_create(Goal *g);
int goal_edit(const Goal *g);
/* Aparta dinero: from y to pueden ser la misma cuenta. Nunca crea dinero. */
int goal_contribute(int64_t goal_id, int64_t from, int64_t to, int64_t amount, const char *iso);
int goal_withdraw(int64_t goal_id, int64_t from, int64_t to, int64_t amount, const char *iso);
int goal_buy(int64_t goal_id, int64_t account_id, int64_t price, const char *iso);
int goal_discard(int64_t goal_id);
int goal_reopen(int64_t goal_id);
/* Recalcula el estado según lo ahorrado. reopen: también si figuraba comprado. */
int goal_refresh(int64_t goal_id, int reopen);
/* Días que faltan ahorrando `monthly` por mes; -1 si no se llega. */
int64_t goal_days_left(int64_t remaining, int64_t monthly);
const char *goal_status_label(const char *status);
const char *priority_label(int priority);
#endif
