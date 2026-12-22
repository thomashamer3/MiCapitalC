#ifndef BACKUP_SERVICE_H
#define BACKUP_SERVICE_H
#include <stddef.h>
int backup_make(const char *kind, char *path_out, size_t size); /* "manual", "automatico"... */
int backup_daily(void);                    /* una automática por día */
int backup_restore(const char *path, char *safety_path, size_t size);
int export_csv(char *dir_out, size_t size);
int export_json(char *path_out, size_t size);
#endif
