#ifndef QUOTES_API_H
#define QUOTES_API_H
#include "../repositories/rates_repo.h"

#define URL_DOLARES "https://dolarapi.com/v1/dolares"
#define URL_MONEDAS "https://dolarapi.com/v1/cotizaciones"
#define URL_INFLACION "https://api.argentinadatos.com/v1/finanzas/indices/inflacion"
#define URL_TASA "https://api.argentinadatos.com/v1/finanzas/tasas/depositos30Dias"
/* Cuántas millonésimas vale una unidad del JSON. */
#define INFLACION_SCALE 10000.0 /* viene en por ciento */
#define TASA_SCALE 1000000.0 /* viene como fracción: 0,2144 = 21,44 % */

/* El análisis está separado de la descarga para poder probarlo sin Internet. */
int parse_exchange_rates(const char *json, ExchangeRate **out, int *n);
int parse_indicator(const char *json, const char *name, double scale, Indicator **out, int *n);
int api_exchange_rates(const char *url, ExchangeRate **out, int *n);
int api_indicator(const char *url, const char *name, double scale, Indicator **out, int *n);
#endif
