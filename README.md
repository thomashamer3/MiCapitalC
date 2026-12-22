# MiCapitalC

Programa de consola para manejar tu dinero. Está hecho en C17 y guarda todo en SQLite, en tu computadora.

## Usarlo

Compilá el proyecto (ver [Compilar](#compilar)) y abrí `bin/Release/MiCapitalC.exe`, o `build/MiCapitalC.exe` si usaste CMake. Es un solo archivo: no necesita DLL.

1. Creá una cuenta en **3 Cuentas y ahorros**.
2. Cargá un sueldo en **1 Ingresos**.
3. Cargá tus gastos en **2 Gastos y movimientos**.

En cualquier pregunta, `x` cancela. Los importes se escriben así: `150.000,50` o `150000`.

Tus datos están en `%APPDATA%\MiCapitalC\micapital.db`. Para usar otro archivo: `MiCapitalC.exe otra.db`.
Las copias y exportaciones quedan en carpetas al lado de ese archivo. Ni la base ni las copias están cifradas.

## Compilar

**Code::Blocks:** abrí `MiCapitalC.cbp` y compilá Debug o Release. Usa MSYS2 mingw64 con libcurl.

**CMake** (con `C:\msys64\mingw64\bin` en el PATH):

    cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc
    cmake --build build
    ctest --test-dir build

Si falta libcurl, CMake compila igual, pero sin la descarga de cotizaciones.

## Dónde está cada pedido

| Pedido | Menú |
|---|---|
| A. Resumen general | Pantalla principal |
| B. Sueldos y otros cobros, con fecha y hora | 1 |
| C. Cuentas, monedas, saldos, historial | 3 |
| C. Transferencias | 2 → 2 |
| D. Objetivos, aportes, progreso, tiempo que falta, compra | 4 |
| E. Tasas, TNA y TEA, intereses, variación del saldo | 5 |
| F. Historial, ajustes, correcciones, anulaciones | 2 |
| G. Proyecciones y escenarios | 6 |
| H. Estadísticas y comparación entre meses | 7 |
| I. Dólar, monedas, inflación, tasa de referencia | 8 |
| J. Copias, restaurar, historial, CSV, JSON | 10 |
| Calendario financiero | 9 → 1 |
| Fondo de emergencia | 9 → 2 |
| Calculadora de libertad de compra | 4 → 6 |
| ¿Qué puedo comprar sin perjudicar mis ahorros? | 4 → 7 |
| Historial patrimonial | 9 → 3 |
| Fotografías de saldos | 9 → 4 |
| Recordatorios | 9 → 5 y pantalla principal |
| Diario financiero | 9 → 6 |
| Tasa de ahorro mensual | Pantalla principal y 7 → 1 |
| Un solo registro de movimientos | Cada aporte y compra apunta a un movimiento real |
| Disponible separado de patrimonio | Pantalla principal y 3 |
| Proyecciones separadas de datos reales | 6 y 5: lo estimado está marcado y no se guarda |

## Reglas

- Los importes se guardan en centavos enteros.
- Un movimiento no se borra: se anula con motivo, o se corrige con otro nuevo.
- Transferir o aportar no cuenta como ingreso ni gasto.
- Patrimonio = disponible + ahorrado. Lo apartado para objetivos cuenta como ahorrado.
- Otras monedas se pasan a pesos con la última cotización de compra guardada. Si falta, el programa avisa y no las suma.
- Al abrir, hace una copia automática y una fotografía de saldos por día. Las copias viejas no se borran solas.
- Sin Internet funciona todo, menos actualizar cotizaciones.

## Código

| Carpeta | Qué hace |
|---|---|
| `src/modules` | Menús |
| `src/services` | Reglas y cálculos |
| `src/repositories` | Consultas SQL |
| `src/database` | Conexión, migraciones, copias |
| `src/api` | Consultas a Internet |
| `src/utils` | Fechas, importes, consola |
| `tests` | Pruebas con Unity |
| `third_party` | cJSON y Unity (licencia MIT) |

## Licencia

Copyright (C) 2026 Thomas Hamer.

Este proyecto se distribuye bajo la **GNU General Public License v3.0** (ver
[LICENSE](LICENSE)): se puede usar, estudiar, modificar y redistribuir, y las
versiones modificadas que se publiquen deben conservar la misma licencia.

cJSON y Unity conservan su licencia MIT; SQLite es de dominio público.
