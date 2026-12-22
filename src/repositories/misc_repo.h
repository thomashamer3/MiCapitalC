#ifndef MISC_REPO_H
#define MISC_REPO_H
#include "../utils/dates.h"
#include <stddef.h>

typedef struct
{
    int64_t account_id, balance;
    char account[64], currency[4];
    Iso datetime;
} Snapshot;
int snapshot_add(int64_t account_id, int64_t balance, const char *iso);
int snapshot_exists_on(const char *ymd, int *exists);
int snapshot_list(int limit, Snapshot **out, int *n);

typedef struct
{
    int64_t id, amount; /* 0 = sin importe */
    char title[96], kind[16], recurrence[12];
    Ymd due_date;
    int anchor_day;
    Iso done_at;
} Reminder;
int reminder_insert(const Reminder *r);
int reminder_list(const char *from, const char *to, Reminder **out, int *n); /* pendientes */
int reminder_get(int64_t id, Reminder *out);
int reminder_set(int64_t id, const char *due_date, const char *done_at);

typedef struct
{
    int64_t id, goal_id, transaction_id;
    Iso datetime;
    char topic[48], text[1024];
} JournalEntry;
int journal_insert(const JournalEntry *e);
int journal_list(const char *search, int limit, JournalEntry **out, int *n);

int setting_get(const char *key, const char *dflt, char *out, size_t size);
int setting_set(const char *key, const char *value);

typedef struct
{
    int64_t size;
    char path[512], kind[24];
    Iso datetime;
} BackupEntry;
int backup_log(const BackupEntry *b);
int backup_list(BackupEntry **out, int *n); /* más nuevo primero */
#endif
