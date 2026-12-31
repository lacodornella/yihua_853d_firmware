/* Regulacio i proteccions del soldador. Sense registres: es prova sola.
 * La regulacio va en unitats crues de l'ADC (pota 16). El sensor es una resistencia de
 * 49,3 ohm en fred que puja amb la calor; escalfador de 3,4 ohm en fred, uns 26 V AC. */
#ifndef IRON_H
#define IRON_H
#include <stdint.h>
#include <stdbool.h>

/* Calibratge (29-12-2026): recta per 778 = 15 C (en fred) i 1462 = 183 C (el Sn60Pb40
 * s'endureix a la punta). Comprovada a 250 C amb la sonda dins d'una gota d'estany. */
#define CAL_K           2456            /* C per unitat, x 10000 */
#define CAL_OFF         (-1761)         /* C a 0 unitats, x 10 */
#define IRON_C_MIN      50u
#define IRON_C_MAX      400u
#define IRON_C_START    300u
#define IRON_C_SLEEP    200u            /* repos, com feia l'original */
#define IRON_TRIP       2480u           /* tall, passi el que passi: uns 433 C */
#define IRON_OPEN       2800u           /* desconnectat: 3016 mesurat */
#define IRON_SHORT      500u
#define VREF_LO         900u            /* VCC de 5,46 V */
#define VREF_HI         1080u           /* VCC de 4,55 V */

#define IRON_DUTY_TOP   6000u           /* 60,00 %: els trams que caben al quadre */
#define IRON_DUTY_COLD  3000u           /* 30 % en fred = uns 60 W; puja amb la resistencia, a potencia constant */
#define IRON_KP         50              /* 0,50 % per unitat */
#define IRON_BAND       60              /* la integral nomes treballa a prop de la consigna */
#define IRON_JUMP       150u            /* salt impossible en 200 ms */
#define IRON_FLAT       6u              /* lectura quieta = es mou menys de 6 unitats (1,5 C)... */
#define IRON_FLAT_N     150u            /* ...en 30 s, amb mes potencia de la que caldria: Er4 */
#define IRON_SLEEP_N    1500u           /* 5 min sense moure'l: repos (cada pas son 200 ms) */
#define IRON_OFF_N      3000u           /* 10 min sense moure'l: aturat del tot, SBY */

enum { IE_OK, IE_OPEN, IE_SHORT, IE_HOT, IE_STUCK, IE_JUMP, IE_OFF, IE_VCC,
       IE_WDT = 9, IE_START = 10 };     /* a la pantalla: Er1..Er9; Er0 = en arrencar ja era a I */
typedef struct { uint32_t duty, err, idle, flat_n, flat_base, prev; int32_t integ; bool sleep; } iron_t;

static uint32_t iron_raw_to_c(uint32_t raw)
{
    int32_t t = ((int32_t)raw * CAL_K + CAL_OFF * 1000 + 5000) / 10000;
    return t < 0 ? 0u : (uint32_t)t;
}
static uint32_t iron_c_to_raw(uint32_t c)
{
    return (uint32_t)(((int32_t)c * 10000 - CAL_OFF * 1000 + CAL_K / 2) / CAL_K);
}
_Static_assert((IRON_C_MAX * 10000 - CAL_OFF * 1000) / CAL_K + 120u < IRON_TRIP && IRON_TRIP + 300u < IRON_OPEN, "limits");

/* Resistencia de l'escalfador respecte de en fred, x 1000 (estimat: el doble a uns 400 C). */
static uint32_t iron_rrel(uint32_t c) { return c <= 20u ? 1000u : 1000u + (c - 20u) * 26u / 10u; }
/* Potencia per mantenir c graus en repos, 0,01 %. Ajustat a 21,5 % mesurat a 297 C. */
static uint32_t iron_hold(uint32_t c) { return c <= 15u ? 0u : (c - 15u) * iron_rrel(c) * 443u / 100000u; }

/* Un pas cada 200 ms. on = SOLDER a I; moved = el manec s'ha mogut o s'ha tocat K3/K4.
 * Un error nomes s'esborra posant SOLDER a O. */
static void iron_step(iron_t *s, bool on, uint32_t raw, uint32_t vref, uint32_t target_c, bool moved)
{
    s->duty = 0u;
    if (!on) { s->err = IE_OK; s->idle = 0u; s->sleep = false; s->flat_n = 0u; s->prev = 0u; s->integ = 0; return; }
    if (s->err != IE_OK) { return; }

    s->idle = moved ? 0u : s->idle + 1u;
    if      (raw >= IRON_OPEN)                   { s->err = IE_OPEN; }
    else if (raw >= IRON_TRIP)                   { s->err = IE_HOT; }
    else if (raw <= IRON_SHORT)                  { s->err = IE_SHORT; }
    else if (vref < VREF_LO || vref > VREF_HI)   { s->err = IE_VCC; }
    else if (s->idle >= IRON_OFF_N)              { s->err = IE_OFF; }
    else if (s->prev != 0u && (raw > s->prev ? raw - s->prev : s->prev - raw) > IRON_JUMP) { s->err = IE_JUMP; }
    s->prev = raw;
    if (s->err != IE_OK) { return; }

    s->sleep = s->idle >= IRON_SLEEP_N;
    if (target_c > IRON_C_MAX) { target_c = IRON_C_MAX; }
    if (s->sleep && target_c > IRON_C_SLEEP) { target_c = IRON_C_SLEEP; }

    uint32_t c = iron_raw_to_c(raw);
    int32_t hold = (int32_t)iron_hold(target_c);
    int32_t e = (int32_t)iron_c_to_raw(target_c) - (int32_t)raw;
    if (e > -IRON_BAND && e < IRON_BAND) { s->integ += e; }
    else if (e <= -IRON_BAND)            { s->integ = 0; }
    if (s->integ < -hold)            { s->integ = -hold; }
    if (s->integ > hold / 2 + 500)   { s->integ = hold / 2 + 500; }
    int32_t max = (int32_t)(IRON_DUTY_COLD * iron_rrel(c) / 1000u);
    if (max > (int32_t)IRON_DUTY_TOP) { max = (int32_t)IRON_DUTY_TOP; }
    int32_t d = hold + e * IRON_KP + s->integ;
    if (d < 0 || e <= -IRON_BAND) { d = 0; }
    if (d > max) { d = max; }

    /* Molta mes potencia de la normal i la lectura quieta: sensor encallat o escalfador tallat.
     * Si el sensor s'encalla per sota de la consigna, la integral acaba passant d'aquest llindar. */
    uint32_t normal = iron_hold(c) * 3u / 2u + 500u;
    uint32_t diff = raw > s->flat_base ? raw - s->flat_base : s->flat_base - raw;
    if ((uint32_t)d <= normal) { s->flat_n = 0u; }
    else {
        if (s->flat_n == 0u || diff >= IRON_FLAT) { s->flat_base = raw; s->flat_n = 0u; }
        if (++s->flat_n > IRON_FLAT_N) { s->err = IE_STUCK; return; }
    }
    s->duty = (uint32_t)d;
}
#endif
