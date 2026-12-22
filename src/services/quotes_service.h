#ifndef QUOTES_SERVICE_H
#define QUOTES_SERVICE_H
#include "../repositories/rates_repo.h"

typedef struct
{
    const char *name;
    int rc, count;
    char error[256];
} QuoteUpdate;
#define QUOTE_SOURCES 4
/* Cada fuente se baja y guarda por separado: si una falla, las demás siguen. */
void quotes_update(QuoteUpdate out[QUOTE_SOURCES]);
int quote_add_manual(const char *currency, int64_t buy, int64_t sell);
int inflation_add_manual(const char *ym, int64_t ppm);
#endif
