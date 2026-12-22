#ifndef TX_SERVICE_H
#define TX_SERVICE_H
#include "../repositories/tx_repo.h"

/* Ingreso, gasto (importe positivo), interés o ajuste (con signo). */
int tx_add(Tx *t);
/* Igual, sin abrir transacción y con el importe ya firmado. */
int tx_insert_checked(Tx *t);
int adjust_to(int64_t account_id, int64_t real_balance, const char *reason);
/* Dos movimientos relacionados. No es ingreso ni gasto. */
int transfer_add(int64_t from, int64_t to, int64_t out, int64_t in, const char *iso, const char *description);
/* Igual, sin abrir transacción: para usar dentro de otra operación. */
int transfer_legs(int64_t from, int64_t to, int64_t out, int64_t in, const char *iso, const char *description,
                  const char *type, int64_t goal_id, int64_t *out_id, int64_t *in_id);
int tx_void(int64_t id, const char *reason); /* anula también la otra pata y revisa el objetivo */
int tx_correct(int64_t id, Tx *fixed, const char *reason); /* anula y crea uno nuevo */
#endif
