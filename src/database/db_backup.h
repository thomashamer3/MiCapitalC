#ifndef DB_BACKUP_H
#define DB_BACKUP_H
int db_backup_to(const char *path);     /* no pisa archivos; comprueba la copia */
int db_check_file(const char *path);    /* ¿es una base sana de MiCapitalC? */
int db_restore_from(const char *path);  /* reemplaza los datos actuales */
#endif
