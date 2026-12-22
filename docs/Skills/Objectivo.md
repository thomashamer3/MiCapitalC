Vamos a crear una aplicación 100% en C, para consola/terminal y SQLite, pensada exclusivamente para tu autogestión financiera.

No quiero que termine convirtiéndose en un sistema contable empresarial ni en una aplicación bancaria. La idea es que sea tu herramienta privada para responder preguntas como:
- ¿Cuánto dinero tengo realmente?
- ¿Cuánto cobré y cuándo?
- ¿Cuánto estoy ahorrando?
- ¿Cuánto dinero estoy generando por día?
- ¿Cuáles son mis próximos objetivos de compra?
- ¿Qué puedo comprar sin perjudicar mis ahorros?
- ¿Cómo evolucionó mi dinero desde que empecé a utilizar el programa?
- ¿Cuánto podría tener dentro de 3, 6 o 12 meses?
Mi propuesta es construirlo como un pequeño sistema personal de gestión patrimonial, con una interfaz de terminal agradable, navegación por menús y almacenamiento SQLite.

2. Módulos funcionales
Separaría el proyecto en diez módulos. Algunos estarán disponibles desde el principio y otros se incorporarán progresivamente.
A. Dashboard — Resumen general
La pantalla principal debería mostrar:
- Patrimonio total.
- Dinero disponible.
- Dinero ahorrado.
- Total de ingresos del mes.
- Total de gastos del mes.
- Rendimientos obtenidos.
- Próxima compra planificada.
- Últimos movimientos.

B. Ingresos — Sueldos y otros cobros
Este módulo es especialmente importante porque querés registrar los sueldos con fecha y hora.

Cada ingreso debería tener:
Campo	Ejemplo
Concepto	Sueldo noviembre
Importe	$850.000
Fecha	02/12/2026
Hora	14:35
Categoría	Sueldo
Cuenta	Banco
Observaciones	Pago mensual

También permitiría registrar:
- Sueldo mensual.
- Aguinaldo.
- Bonificaciones.
- Horas extras.
- Trabajos adicionales.
- Ventas.
- Regalos.
- Otros ingresos.
Idea importante: conservar la fecha y hora exactas en las que recibiste el dinero, no solamente el mes al que corresponde el sueldo.
C. Ahorros — Administración del capital
Acá registrarías dónde tenés tu dinero.

Ejemplos:
- Efectivo.
- Cuenta bancaria.
- Mercado Pago.
- Ualá.
- Dólares.
- Plazo fijo.
- Otras inversiones.
Cada cuenta tendría:
- Nombre.
- Tipo.
- Moneda.
- Saldo actual.
- Fecha de creación.
- Historial de movimientos.
También permitiría transferir dinero entre cuentas sin contabilizarlo como un ingreso o gasto nuevo.
D. Objetivos — Cosas que querés comprar
Este módulo me parece uno de los más interesantes.

Podrías registrar cualquier compra que tengas en mente.
Campo	Ejemplo
Producto	Auriculares HyperX
Precio estimado	$150.000
Prioridad	Media
Categoría	Tecnología
Fecha deseada	Marzo 2027
Estado	Ahorrando

Cada objetivo tendría un progreso de ahorro.

Además, distinguiría entre:
- Quiero comprarlo.
- Estoy ahorrando.
- Ya tengo el dinero.
- Comprado.
- Descartado.
Y algo muy útil: calcular cuántos días o meses faltan para alcanzar el objetivo según tu capacidad de ahorro.
E. Rendimientos — ¿Cuánto crece mi dinero?
Acá registraríamos el crecimiento de tu capital.

Por ejemplo:
- Rendimiento diario.
- Rendimiento mensual.
- Tasa nominal anual (TNA).
- Tasa efectiva anual (TEA).
- Intereses recibidos.
- Variación del saldo.
Podrías tener diferentes tasas para diferentes cuentas.

No asumiría que todo tu dinero genera intereses. El efectivo, por ejemplo, puede tener rendimiento cero.
F. Movimientos — Historial financiero
Un registro centralizado de:
- Ingresos.
- Gastos.
- Transferencias.
- Aportes a ahorros.
- Retiros.
- Intereses.
- Ajustes manuales.
Esto permitirá reconstruir tu situación financiera en cualquier fecha.
G. Proyecciones — Simulador personal
Podrías simular escenarios:
- ¿Cuánto tendré en 30 días?
- ¿Y en seis meses?
- ¿Qué pasa si ahorro $100.000 mensuales?
- ¿Qué pasa si compro algo de $300.000?
- ¿Cuánto tendría si reinvierto los intereses?
Importante: las proyecciones serán estimaciones, no promesas de rendimiento.
H. Estadísticas
- Ingresos por mes.
- Gastos por mes.
- Evolución del patrimonio.
- Porcentaje de ahorro.
- Rendimiento acumulado.
- Compras realizadas.
- Comparación entre meses.
I. Cotizaciones y tasas externas
Más adelante podemos conectar APIs para consultar:
- Dólar oficial.
- Dólar MEP.
- Dólar blue.
- Inflación.
- Tasas de referencia.
- Cotizaciones de monedas.
No haría que la aplicación dependa de Internet. Guardaría las cotizaciones con fecha y hora en SQLite y permitiría seguir trabajando sin conexión.
J. Copias de seguridad
- Exportar CSV.
- Exportar JSON.
- Backup de SQLite.
- Restaurar una copia anterior.
- Historial de backups.

Responsabilidad de cada capa
Capa	Responsabilidad
Modules	Menús y operaciones del usuario
Services	Reglas de negocio y cálculos
Repositories	Consultas SQL y persistencia
Database	Conexión, migraciones y transacciones
API	Consultas externas
Utils	Fechas, importes, validaciones

La idea es que si mañana querés cambiar SQLite o incorporar una API nueva, no tengas que modificar todos los módulos.
4. Diseño de la base de datos SQLite
Esta es una de las decisiones más importantes.

No quiero que guardemos simplemente un número que represente cuánto dinero tenés. Necesitamos poder reconstruir de dónde vino, adónde fue y cuánto tenías en un momento determinado.

Propongo estas tablas:
Modelo relacional inicial
accounts
Cuentas y lugares donde guardás dinero.id · name · type · currency · initial_balance

transactions
Todos los movimientos de dinero.id · account_id · type · amount · datetime · description

income_details
Información adicional de sueldos y otros ingresos.transaction_id · category · period · employer

goals
Objetivos de compra y ahorro.id · name · target_amount · priority · status

goal_contributions
Aportes realizados a cada objetivo.id · goal_id · amount · datetime

interest_rates
Tasas configuradas para las cuentas.id · account_id · rate · rate_type · valid_from

exchange_rates
Cotizaciones de monedas.id · base_currency · quote_currency · rate · datetime

balance_snapshots
Fotografías históricas de tu patrimonio.id · account_id · balance · datetime


Algunas decisiones de diseño
1. Importes monetarios sin float ni double.

Guardaría los importes como enteros en unidades mínimas de cada moneda.

Por ejemplo:
- $100.000,50 = 10000050 centavos.
- $25.000,00 = 2500000 centavos.
Así evitamos errores de precisión en los cálculos.

2. Fecha y hora completas.

Utilizaría ISO 8601 con zona horaria:
2026-12-02T14:35:00-03:00


Esto permite diferenciar dos cobros del mismo día y reconstruir correctamente cuándo ocurrió cada movimiento.

3. Los movimientos no se eliminan silenciosamente.

Si cometés un error, se podrá corregir o anular conservando un registro de la modificación. Esto ayuda a mantener el historial consistente.

4. Los saldos se calculan a partir de los movimientos.

El saldo de una cuenta será el saldo inicial más sus movimientos. Los snapshots servirán para comparar y verificar, no para sustituir el historial.

5. Transferencias internas.

Una transferencia debe generar dos movimientos relacionados: uno de salida y otro de entrada. No debe contar como ingreso ni gasto.

6. Ideas adicionales que te recomiendo
Hay algunas funcionalidades que no son habituales en los gestores de gastos y que creo que encajan muy bien con tu objetivo de autogestionarte.

Calendario financiero

Una línea temporal donde puedas ver cuándo cobraste, cuándo recibiste intereses, cuándo hiciste compras y cuándo tenés pagos previstos.




Fondo de emergencia

Definir cuánto dinero querés reservar para emergencias. Por ejemplo, alcanzar el equivalente a tres o seis meses de gastos.




Calculadora de libertad de compra

Antes de comprar algo, introducir su precio y comprobar cuánto patrimonio te quedaría, qué porcentaje representa y cuánto tardarías en recuperar ese dinero.




Historial patrimonial

Consultar cuánto dinero tenías el mes pasado, hace seis meses o al comenzar a utilizar el programa.




Recordatorios personales

Avisos de sueldo esperado, vencimientos, objetivos próximos a cumplirse y revisiones periódicas de tus ahorros.




Diario financiero

Agregar notas personales: por qué hiciste una compra, por qué decidiste ahorrar o qué objetivo estás priorizando.



Una función que agregaría especialmente es un indicador de ahorro mensual:
\[
\text{Tasa de ahorro} =
\frac{\text{Ingresos - Gastos}}{\text{Ingresos}}\times100
\]

Así podrías comprobar si estás ahorrando más o menos que el mes anterior.
7. Stack tecnológico definitivo
Mi propuesta inicial:
Componente	Tecnología
Lenguaje	C17
Base de datos	SQLite 3
Interfaz	Consola ANSI
Build system	CMake
Acceso a DB	SQLite C API
HTTP	libcurl (futuro)
JSON	cJSON (futuro)
Tests	Unity
Gráficos terminal	ASCII / Unicode
Documentación	Markdown

No incorporaría ncurses o PDCurses desde el primer día. Empezaría con menús de consola tradicionales y colores ANSI. Más adelante podemos convertirlo en una TUI con paneles, tablas, navegación por teclado y gráficos.
8. Roadmap de desarrollo
1. Fase 1 — Fundación
   Primera prioridad
   - Crear estructura del repositorio.
   - Configurar CMake.
   - Inicializar SQLite.
   - Crear migraciones.
   - Implementar navegación principal.
2. Fase 2 — Finanzas básicas
   - Registrar sueldos con fecha y hora.
   - Registrar ingresos adicionales.
   - Crear cuentas y ahorros.
   - Registrar gastos.
   - Consultar saldos e historial.
3. Fase 3 — Objetivos
   - Crear lista de compras.
   - Establecer prioridades.
   - Registrar aportes.
   - Calcular progreso.
   - Simular compras.
4. Fase 4 — Rendimientos
   - Tasas configurables.
   - Intereses diarios y mensuales.
   - Historial de rendimientos.
   - Intereses compuestos.
5. Fase 5 — Inteligencia financiera
   - Proyecciones.
   - Estadísticas.
   - Cotizaciones mediante APIs.
   - Comparación con inflación.
6. Fase 6 — Calidad y distribución
   - Backups automáticos.
   - Exportación CSV/JSON.
   - Tests.
   - Ejecutable para Windows.

9. Tres decisiones que quiero dejar claras antes de programar
Para evitar problemas futuros, hay tres cuestiones de diseño que definiría desde el principio:
1. Un único registro de movimientos: los aportes a objetivos, transferencias y compras deben estar relacionados con los movimientos reales, sin duplicar dinero.
2. Separación entre dinero disponible y patrimonio: no todo el patrimonio necesariamente está disponible para gastar.
3. Proyecciones separadas de datos reales: nunca mezclar intereses estimados con dinero efectivamente recibido.
