#include "money.h"
#include "util.h"
#include <ctype.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

int decimal_parse(const char *text, int decimals, int allow_negative, int64_t *out)
{
    char s[64];
    size_t n = 0;
    int negative = 0;

    for (const char *p = text; *p; p++)
    {
        if (isspace((unsigned char)*p)) continue;
        if (n + 1 >= sizeof s) return fail("El número es demasiado largo.");
        s[n++] = *p;
    }
    s[n] = '\0';
    const char *p = s;
    if (*p == '-')
    {
        negative = 1;
        p++;
    }
    if (*p == '$') p++;
    if (*p == '-' && !negative)
    {
        negative = 1;
        p++;
    }
    if (negative && !allow_negative) return fail("El número no puede ser negativo.");
    if (!isdigit((unsigned char)*p)) return fail("Escribí un número, por ejemplo 150.000,50.");

    int64_t value = 0;
    int group = 0, dots = 0;
    for (; *p && *p != ','; p++)
    {
        if (*p == '.')
        {
            if (group == 0 || group > 3 || (dots && group != 3))
                return fail("Los puntos separan miles de a tres cifras: 1.234.567.");
            dots++;
            group = 0;
            continue;
        }
        if (!isdigit((unsigned char)*p)) return fail("Carácter no válido en el número: '%c'.", *p);
        if (__builtin_mul_overflow(value, 10, &value) || __builtin_add_overflow(value, *p - '0', &value))
            return fail("El número es demasiado grande.");
        group++;
    }
    if (dots && group != 3)
        return fail("Número ambiguo: usá coma para los decimales (1234,50) y punto para los miles (1.234).");

    int dec = 0;
    if (*p == ',')
    {
        for (p++; *p; p++, dec++)
        {
            if (!isdigit((unsigned char)*p) || dec >= decimals)
                return fail("Después de la coma van hasta %d cifras.", decimals);
            if (__builtin_mul_overflow(value, 10, &value) || __builtin_add_overflow(value, *p - '0', &value))
                return fail("El número es demasiado grande.");
        }
        if (dec == 0) return fail("Faltan los decimales después de la coma.");
    }
    for (; dec < decimals; dec++)
        if (__builtin_mul_overflow(value, 10, &value)) return fail("El número es demasiado grande.");
    if (value > MONEY_MAX) return fail("El número es demasiado grande.");
    *out = negative ? -value : value;
    return 0;
}

int money_parse(const char *text, int64_t *out)
{
    int64_t v = 0;
    if (decimal_parse(text, 2, 0, &v)) return -1;
    if (v == 0) return fail("El importe debe ser mayor que cero.");
    *out = v;
    return 0;
}

int money_parse_signed(const char *text, int64_t *out)
{
    return decimal_parse(text, 2, 1, out);
}
int rate_parse(const char *percent, int64_t *ppm)
{
    int64_t v = 0;
    if (decimal_parse(percent, 4, 0, &v)) return -1;
    if (v > 100 * (int64_t)PPM) return fail("La tasa no puede superar 10.000 %%.");
    *ppm = v;
    return 0;
}

int fx_parse(const char *text, int64_t *micro)
{
    int64_t v = 0;
    if (decimal_parse(text, 6, 0, &v)) return -1;
    if (v == 0) return fail("La cotización debe ser mayor que cero.");
    *micro = v;
    return 0;
}

static char *next_buffer(void)
{
    static char ring[32][48];
    static int i;
    return ring[i++ % 32];
}

/* Entero con puntos de miles y `decimals` decimales. */
static void format_decimal(char *out, size_t size, uint64_t v, uint64_t scale, int decimals)
{
    char digits[24];
    int n = snprintf(digits, sizeof digits, "%" PRIu64, v / scale);
    size_t k = 0;
    for (int i = 0; i < n && k + 2 < size; i++)
    {
        if (i && (n - i) % 3 == 0) out[k++] = '.';
        out[k++] = digits[i];
    }
    snprintf(out + k, size - k, ",%0*" PRIu64, decimals, v % scale);
}

const char *money_str(int64_t cents, const char *currency)
{
    char *b = next_buffer(), num[32];
    const char *symbol = !strcmp(currency, "ARS") ? "$" : !strcmp(currency, "USD") ? "US$" : currency;
    uint64_t v = cents < 0 ? 0 - (uint64_t)cents : (uint64_t)cents;
    format_decimal(num, sizeof num, v, 100, 2);
    snprintf(b, 48, "%s%.6s %s", cents < 0 ? "-" : "", symbol, num);
    return b;
}

const char *rate_str(int64_t ppm)
{
    char *b = next_buffer(), num[32];
    uint64_t v = ppm < 0 ? 0 - (uint64_t)ppm : (uint64_t)ppm;
    /* Las tasas chicas (diarias) necesitan más decimales. */
    if (v && v < 10000) format_decimal(num, sizeof num, v, 10000, 4);
    else format_decimal(num, sizeof num, (v + 50) / 100, 100, 2);
    snprintf(b, 48, "%s%s %%", ppm < 0 ? "-" : "", num);
    return b;
}

const char *fx_str(int64_t micro)
{
    char *b = next_buffer();
    format_decimal(b, 48, (uint64_t)(micro + 5000) / 10000, 100, 2);
    return b;
}

int64_t ratio_ppm(int64_t part, int64_t total)
{
    return total ? (int64_t)((__int128)part * PPM / total) : 0;
}

int money_convert(int64_t cents, int64_t micro, int64_t *out)
{
    __int128 v = (__int128)cents * micro;
    v = (v + (v < 0 ? -PPM / 2 : PPM / 2)) / PPM;
    if (v > MONEY_MAX || v < -(__int128)MONEY_MAX) return fail("El importe convertido es demasiado grande.");
    *out = (int64_t)v;
    return 0;
}
