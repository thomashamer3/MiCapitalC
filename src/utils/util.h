#ifndef UTIL_H
#define UTIL_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Convención de todo el proyecto: 0 = bien, -1 = error (motivo en err_msg). */
int fail(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
const char *err_msg(void);

/* Agranda una lista dinámica para que entre el elemento n. */
void *list_grow(void *list, int n, size_t item_size);

/* Copia sin cortar un carácter UTF-8 por la mitad. */
void str_copy(char *dst, size_t size, const char *src);

/* Crea la carpeta; si ya existe no hace nada. */
void dir_make(const char *path);
/* Carpeta que contiene a `path`, terminada en separador ("" si no tiene). */
void path_dir(const char *path, char *out, size_t size);
#endif
