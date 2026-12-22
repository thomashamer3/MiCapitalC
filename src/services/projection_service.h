#ifndef PROJECTION_SERVICE_H
#define PROJECTION_SERVICE_H
#include <stdint.h>

/* Solo lee: una proyección nunca guarda movimientos. */
typedef struct
{
    int months;
    int64_t monthly_saving; /* en pesos; puede ser negativo */
    int64_t purchase;       /* compra única hoy */
    int64_t account_id;     /* cuenta que recibe el ahorro y paga la compra; 0 = sin interés */
    int reinvest;
} ProjectionInput;
typedef struct
{
    int64_t start, end, interest;
} ProjectionResult;

int project(const ProjectionInput *in, ProjectionResult *out);
#endif
