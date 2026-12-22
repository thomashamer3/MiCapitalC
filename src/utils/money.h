#ifndef MONEY_H
#define MONEY_H
#include <stdint.h>

#define MONEY_MAX INT64_C(9000000000000000) /* 90 billones de pesos, en centavos */
#define PPM 1000000                         /* tasas: 1.000.000 = 100 %; cotizaciones: 1,000000 */

/* Lee un número escrito al estilo argentino ("1.234,50") como entero con
   `decimals` decimales. Rechaza lo ambiguo ("1.5", "1,234.50"). */
int decimal_parse(const char *text, int decimals, int allow_negative, int64_t *out);
int money_parse(const char *text, int64_t *out);          /* centavos, > 0 */
int money_parse_signed(const char *text, int64_t *out);   /* centavos, con signo */
int rate_parse(const char *percent, int64_t *ppm);        /* "35,5" -> 355000 */
int fx_parse(const char *text, int64_t *micro);           /* "1480,5" -> 1480500000 */

/* Texto listo para mostrar. Vale hasta 32 llamadas después. */
const char *money_str(int64_t cents, const char *currency);
const char *rate_str(int64_t ppm);
const char *fx_str(int64_t micro);
/* parte/total en ppm; 0 si no hay total. */
int64_t ratio_ppm(int64_t part, int64_t total);
/* cents * micro / 1.000.000, redondeado. */
int money_convert(int64_t cents, int64_t micro, int64_t *out);
#endif
