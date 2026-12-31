/* Regulacio i proteccions de l'aire calent. Sense registres: es prova sola.
 * Escalfador de 76,5 ohm a 230 V = uns 690 W. Lectura = ADC de la pota 17 (termoparell).
 * Potencies en 0,01 %. */
#ifndef AIR_H
#define AIR_H
#include "iron.h"

/* Calibratge (29-12-2026), sonda a 5 mm de la boca: 235 = 90 C, 560 = 175-180 C, 730 = 220-230 C.
 * C = 22 + lectura / 3,6. Per sobre de 225 C es extrapolat. */
#define AIR_C0         22u
#define AIR_C_MIN      100u
#define AIR_C_OFF      99u      /* consigna sota el minim: nomes ventilador, escalfador bloquejat */
#define AIR_C_MAX      450u
#define AIR_C_START    200u
#define AIR_TRIP       1760u    /* tall, passi el que passi: uns 511 C */

#define AIR_JUMP       200u     /* salt impossible en 200 ms (55 C) */
#define AIR_FAN_N      15u      /* 3 s de ventilador abans de res */
#define AIR_CHECK_N    15u      /* 3 s amb el rele tancat i el triac apagat... */
#define AIR_CHECK_RISE 30u      /* ...si puja mes d'aixo, el triac condueix sol: Er8 */
#define AIR_KP         6        /* 0,06 % per unitat = 0,22 % per C */
#define AIR_BAND       250      /* la integral nomes treballa a menys de 70 C de la consigna */
#define AIR_SOFT_0     2000u    /* arrencada suau: 20 %... */
#define AIR_SOFT_INC   200u     /* ...i 10 % mes cada segon */
#define AIR_COLD       12u      /* encara com en fred... */
#define AIR_COLD_SUM   75000u   /* ...despres de 150 %.s d'energia (15 s al 10 %): Er4 */
#define AIR_FLAT       10u      /* lectura quieta (3 C)... */
#define AIR_FLAT_N     50u      /* ...10 s, amb molta mes potencia de la normal: Er4 */
#define AIR_NOAIR_N    25u      /* 5 s molt mes calent del que toca per la potencia: Er9, sense aire */
#define AIR_IDLE_N     9000u    /* 30 min sense tocar res: SBY */
#define AIR_COOL_RAW   60u      /* en apagar, ventilador fins a uns 39 C... */
#define AIR_COOL_LOW_N 75u      /* ...durant 15 s seguits... */
#define AIR_COOL_ON    150u     /* un cop aturat, nomes torna a arrencar per sobre d'uns 64 C */
#define AIR_COOL_MIN   150u     /* ...30 s com a minim... */
#define AIR_COOL_MAX   900u     /* ...i 3 min com a maxim */
#define AIR_FAN_MV     5000u    /* tensio minima del ventilador (pota 15). Mesurat: 0,0 aturat, 9,4 al minim, 29,1 al maxim */
#define AIR_FAN_LOW_N  5u       /* ...durant 1 s: Er2 */
enum { IE_FANV = 2, IE_TRIAC = 8, IE_NOAIR = 9 };

typedef struct { uint32_t relay, duty, cool, err, t, base, prev, fan_n, since, used, low_n, sum, flat_n, flat_base, hot_n, idle, pf, fv_n;
                 int32_t integ; } air_t;

static uint32_t air_raw_to_c(uint32_t raw) { return AIR_C0 + (raw * 10u + 18u) / 36u; }
static uint32_t air_c_to_raw(uint32_t c)   { return c <= AIR_C0 ? 0u : (c - AIR_C0) * 36u / 10u; }
_Static_assert((AIR_C_MAX - AIR_C0) * 36u / 10u + 150u < AIR_TRIP && AIR_TRIP + 1000u < IRON_OPEN, "limits de l'aire");
/* Potencia per mantenir c graus: mesurat, 16 % a 177 C i 21 % a 225 C (9,7 C per 1 %) amb el ventilador al 100 %. */
static uint32_t air_hold(uint32_t c, uint32_t fan) { return c <= AIR_C0 ? 0u : (c - AIR_C0) * fan * 10u / 97u; }

/* Un pas cada 200 ms. on = REWORK a I; park = pistola al suport (no escalfa; els errors es queden); fan = ventilador en % (0 = aturat); moved = s'ha tocat algun comandament.
 * Un error s'esborra posant REWORK a O. */
static void air_step(air_t *s, bool on, bool park, uint32_t raw, uint32_t vref, uint32_t target_c, uint32_t fan, uint32_t fan_mv, bool moved)
{
    if (s->relay) { s->since = 0u; s->used = 1u; }
    else if (s->since < AIR_COOL_MAX) { s->since++; }
    /* Amb marge entre arrencar i aturar: la calor que queda dins la pistola torna a escalfar el sensor. */
    s->low_n = raw < AIR_COOL_RAW ? s->low_n + 1u : 0u;
    if (s->used && s->since < AIR_COOL_MIN)                             { s->cool = 1u; }
    else if (s->since >= AIR_COOL_MAX || raw >= IRON_OPEN)              { s->cool = 0u; }
    else if (raw >= AIR_COOL_ON)                                        { s->cool = 1u; }
    else if (s->low_n >= AIR_COOL_LOW_N)                                { s->cool = 0u; }
    uint32_t last = s->duty;
    s->relay = 0u; s->duty = 0u;
    if (!on) { s->err = IE_OK; s->t = 0u; s->prev = 0u; s->fan_n = 0u; s->idle = 0u; return; }
    if (s->err != IE_OK) { return; }

    s->idle = moved ? 0u : s->idle + 1u;
    if      (raw >= IRON_OPEN)                 { s->err = IE_OPEN; }
    else if (s->prev != 0u && (raw > s->prev ? raw - s->prev : s->prev - raw) > AIR_JUMP) { s->err = IE_JUMP; }
    else if (raw >= AIR_TRIP)                  { s->err = IE_HOT; }
    else if (vref < VREF_LO || vref > VREF_HI) { s->err = IE_VCC; }
    else if (s->idle >= AIR_IDLE_N)            { s->err = IE_OFF; }
    s->prev = raw;
    if (s->err != IE_OK) { return; }

    if (park) { s->idle = 0u; }
    if (park || fan == 0u || target_c < AIR_C_MIN) { s->fan_n = 0u; s->t = 0u; s->fv_n = 0u; return; }   /* mai escalfar sense ventilador */
    s->fv_n = fan_mv < AIR_FAN_MV ? s->fv_n + 1u : 0u;
    if (s->fv_n >= AIR_FAN_LOW_N) { s->err = IE_FANV; return; }
    if (s->fan_n < AIR_FAN_N || (s->t == 0u && s->fv_n != 0u)) { s->fan_n++; return; }
    uint32_t c = air_raw_to_c(raw);
    if (s->t == 0u) {
        s->base = raw; s->sum = 0u; s->integ = 0; s->flat_n = 0u; s->hot_n = 0u;
        s->pf = air_hold(c, fan) * 100u;
    }
    if (s->t < AIR_CHECK_N) {
        s->t++;
        if (raw > s->base + AIR_CHECK_RISE) { s->err = IE_TRIAC; return; }
        s->relay = 1u;
        return;
    }
    if (s->t < 1000u) { s->t++; }

    if (target_c > AIR_C_MAX) { target_c = AIR_C_MAX; }
    int32_t hold = (int32_t)air_hold(target_c, fan);
    int32_t e = (int32_t)air_c_to_raw(target_c) - (int32_t)raw;
    uint32_t max = fan * 100u, soft = AIR_SOFT_0 + (s->t - AIR_CHECK_N) * AIR_SOFT_INC;   /* menys aire, menys potencia */
    if (max > soft) { max = soft; }
    int32_t imax = (hold / 2 + 500) * 12;
    if (e <= -AIR_BAND)     { s->integ = 0; }
    else if (e < 0)         { s->integ += 3 * e; }             /* passar-se es corregeix mes de pressa */
    else if (e < AIR_BAND && last < max) { s->integ += e; }    /* amb la potencia al maxim, no acumula */
    if (s->integ < -hold * 12) { s->integ = -hold * 12; }
    if (s->integ > imax)      { s->integ = imax; }
    int32_t d = hold + e * AIR_KP + s->integ / 12;
    if (d < 0 || e <= -AIR_BAND) { d = 0; }
    if (d > (int32_t)max) { d = (int32_t)max; }

    /* sensor en curt, encallat o escalfador tallat */
    if (raw >= AIR_COLD) { s->sum = 0u; }
    else { s->sum += last; if (s->sum > AIR_COLD_SUM) { s->err = IE_STUCK; return; } }
    uint32_t normal = air_hold(c, fan) * 14u / 10u + 400u;
    if (normal > fan * 95u) { normal = fan * 95u; }
    uint32_t diff = raw > s->flat_base ? raw - s->flat_base : s->flat_base - raw;
    if ((uint32_t)d <= normal || raw < AIR_COLD) { s->flat_n = 0u; }
    else {
        if (s->flat_n == 0u || diff >= AIR_FLAT) { s->flat_base = raw; s->flat_n = 0u; }
        if (++s->flat_n > AIR_FLAT_N) { s->err = IE_STUCK; return; }
    }
    /* sense aire: molt calent per a la potencia mitjana dels ultims 20 s (2,5 vegades el normal i 60 C mes) */
    s->pf = s->pf + last - s->pf / 100u;
    if (c - AIR_C0 > s->pf / 100u * 24u / fan + 60u) { if (++s->hot_n > AIR_NOAIR_N) { s->err = IE_NOAIR; return; } }
    else { s->hot_n = 0u; }

    s->relay = 1u;
    s->duty = (uint32_t)d;
}
#endif
