# MiCapitalC completo

Archivo: `odd/tasks/micapitalc-completo.md` · Engram: `odd/micapitalc-completo/tasks`

- **Objetivo:** implementar todo `docs/Skills/Objectivo.md` (fases 1 a 6).
- **Problema:** hoy el proyecto es un "Hello world".
- **Límite del usuario:** sin commits ni otras acciones de git. Los cambios quedan en disco.
- **TDD:** no activado (nadie lo configuró). Se hacen pruebas funcionales con Unity y `ctest`.
- **Ruta:** delegada a un único escritor (se dispara "Writer trigger": más de 2 archivos no triviales).
- **Entrega:** sin PR ni commits; RDD desactivado.
- **Tamaño:** supera de sobra las 400 líneas por tarea; es un proyecto nuevo y no se divide de forma artificial.

## Decisiones de diseño

- Capas: `src/{utils,database,repositories,services,api,modules}`. `main.c` y `sqlite3.*` quedan en la raíz.
- SQL solo en `database` y `repositories`; entrada y salida de consola solo en `modules` y `utils`.
- Importes: `int64` en centavos, con control de desborde. Tasas: enteros (millonésimas, para que entre una tasa diaria). Cotizaciones: enteros (millonésimas).
- Fecha: ISO 8601 con zona. Se compara con `unixepoch()`; se agrupa por mes local con `substr`.
- Movimientos: no se borran ni cambia su importe (triggers). Se anulan con motivo; corregir = anular + crear uno nuevo con `corrects_id`.
- Transferencia: dos patas con el mismo `transfer_id`; se anulan juntas; no son ingreso ni gasto.
- Aporte a objetivo: par de movimientos (puede ser en la misma cuenta, neto cero) ligado a `goal_contributions.transaction_id`. Anular el par anula el aporte. Nunca crea dinero.
- Comprar objetivo: un gasto con `goal_id`; libera lo apartado.
- Patrimonio = disponible + ahorrado. Disponible = cuentas marcadas disponibles − apartado en ellas.
- Otras monedas: se convierten con la última cotización guardada a esa fecha; si falta, se avisa y no se suma.
- Proyecciones: solo lectura; jamás escriben movimientos.
- Base en `%APPDATA%\MiCapitalC\micapital.db`; se puede cambiar con argumento o `MICAPITALC_DB`.
- HTTP: libcurl opcional en compilación (sin ella funciona todo salvo descargar). Unity copiado de MiFutbolC; cJSON 1.7.19 original de `Terminados/Bibliotecas C` (la de MiFutbolC estaba modificada y no compilaba sola).
- Restaurar: valida la copia, hace un respaldo previo y recién entonces reemplaza.

## Tareas

- [x] T1 Fundación: estructura, CMake (C17), `.cbp`, migraciones, menú principal, utils.
- [x] T2 Finanzas: cuentas, ingresos con detalle, gastos, transferencias, historial, anular y corregir, dashboard.
- [x] T3 Objetivos: estados, prioridades, aportes, progreso, tiempo restante, compra, calculadora de libertad de compra.
- [x] T4 Rendimientos: tasas por cuenta con vigencia, TNA/TEA, intereses recibidos, variación, estimados aparte.
- [x] T5 Inteligencia: proyecciones, estadísticas, cotizaciones manuales y por API, inflación, historial patrimonial, snapshots.
- [x] T6 Extras: calendario, fondo de emergencia, recordatorios, diario, tasa de ahorro mensual.
- [x] T7 Calidad: backups automáticos, restaurar, CSV/JSON, tests Unity, ejecutable Windows, README.

## Criterios de aceptación

- Compila sin avisos con `-Wall -Wextra` y `ctest` pasa.
- Cada punto de los módulos A a J y de la sección 6 es accesible desde el menú.
- Recorrido completo por consola con una base temporal, sin tocar `%APPDATA%`.

## Evidencia

- Code::Blocks, Debug y Release: 0 errores, 0 avisos. Un solo `.exe`, sin DLL de terceros.
- CMake + Ninja: sin avisos en nuestro código. `ctest`: 1 de 1; Unity: 27 pruebas, 0 fallas.
- Recorrido por los 10 menús con base temporal en una ruta con acentos: salida 0.
- Entrada cortada en 87 puntos: siempre salió limpio.
- Teclado real en consola de Windows: guardó "Cajón ñandú €" y salió con 0.
- Descarga real: dólar 7, monedas 5, inflación 682, tasa 6590. Sin conexión: avisa y sigue.
- Corregido al probar: escala de la tasa (venía como fracción), hora UTC, orden de librerías, pausa de más.
- `%APPDATA%\MiCapitalC` no se creó durante las pruebas.
- Sin git, por pedido del usuario: no hay commits. CodeGraph no se creó: `gentle-ai` no está instalado.

- Revisión posterior: archivar una cuenta ahora exige que no tenga dinero apartado. Compilación CMake Release y Debug sin avisos; Unity 27 de 27. Los `.exe` de `bin` salen de esa compilación (Code::Blocks no se volvió a correr).

Siguiente: ninguno pendiente.

2026-12-22: el usuario autorizó crear el repositorio y publicarlo con GPL-3.0; el límite "sin git" queda sin efecto.
