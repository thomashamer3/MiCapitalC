#ifndef CONSOLE_H
#define CONSOLE_H
#include "dates.h"
#include <stdint.h>
#include <stdio.h>

/* Colores: cadena vacía si la salida no es una terminal. */
#define C_RESET con_color("\033[0m")
#define C_BOLD con_color("\033[1m")
#define C_DIM con_color("\033[90m")
#define C_RED con_color("\033[31m")
#define C_GREEN con_color("\033[32m")
#define C_YELLOW con_color("\033[33m")
#define C_CYAN con_color("\033[36m")

void con_init(void);
const char *con_color(const char *code);
void con_title(const char *title);
void con_ok(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
void con_warn(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
void con_error(void);                       /* muestra err_msg() */
int con_result(int rc, const char *ok);     /* avisa éxito o error; devuelve rc */
void con_pause(void);
void con_cell(const char *text, int width); /* width < 0: alinea a la derecha */
void con_bar(int64_t value, int64_t max, int width);

int con_eof(void);
int con_line(char *out, size_t size);       /* 0 si se terminó la entrada */

/* Preguntas. Devuelven 1 si hay respuesta y 0 si se canceló ("x" o fin de entrada). */
int ask_text(const char *label, char *out, size_t size, int required);
int ask_money(const char *label, int64_t *out);
int ask_money_optional(const char *label, int64_t *out); /* vacío = deja el valor actual */
int ask_signed_money(const char *label, int64_t *out);
int ask_rate(const char *label, int64_t *ppm);
int ask_fx(const char *label, int64_t *micro);
int ask_int(const char *label, int min, int max, int dflt, int *out);
int ask_datetime(Iso out);                  /* fecha y hora pasadas o presentes */
int ask_date(const char *label, Ymd out);
int ask_date_optional(const char *label, Ymd out); /* "" si se deja vacío */
int ask_month(const char *label, Ym out);
int ask_yes(const char *label);
int ask_choice(const char *label, const char *const *options, int n, int dflt, int *out); /* 0..n-1 */

typedef struct
{
    const char *label;
    void (*run)(void);
} MenuItem;
/* Repite el menú hasta que se elige 0. `header` se dibuja antes de cada vuelta. */
void con_menu(const char *title, const MenuItem *items, int n, void (*header)(void), const char *exit_label);
#endif
