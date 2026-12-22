#ifndef GOALS_REPO_H
#define GOALS_REPO_H
#include "../utils/dates.h"

typedef struct
{
    int64_t id, target, saved; /* saved: aportes vigentes */
    char name[96], currency[4], category[48], status[16];
    int priority; /* 1 alta, 2 media, 3 baja */
    Ymd desired_date;
    Iso created_at, closed_at;
} Goal;

typedef struct
{
    int64_t amount, transaction_id;
    Iso datetime;
    char account[64];
    int voided;
} Contribution;

int goal_list(Goal **out, int *n, int include_closed); /* liberar con free */
int goal_get(int64_t id, Goal *out);
int goal_insert(const Goal *g, int64_t *id);
int goal_update(const Goal *g);
int contribution_insert(int64_t goal_id, int64_t amount, const char *iso, int64_t tx_id);
int contribution_list(int64_t goal_id, Contribution **out, int *n);
int contribution_goal_of(int64_t transfer_id, int64_t *goal_id, int64_t *account_id); /* 0 si no es aporte */
#endif
