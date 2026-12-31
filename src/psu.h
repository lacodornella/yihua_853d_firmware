/* Consigna de la font regulable. Sense registres: es prova sola.
 * Pota 32 (PA11) -> R4 200k -> R7 10k -> U3 pota 3, amb C2 de filtre. U3 regula la sortida:
 * sortida = (1 + 100k/15k) x tensio de la pota 3. El micro nomes dona la mitjana de la pota 32.
 * Corrent (pota 14): calibrat el 30-12-2026 amb 82,8 ohm: 63 mA = 69, 122 mA = 135, 175 mA = 195 (vref 973,
 * suposat). Per sobre de 0,18 A es extrapolat. */
#ifndef PSU_H
#define PSU_H
#include <stdint.h>
#include <stdbool.h>

#define PSU_MV_MAX   20000u     /* demanat per l'usuari (original: 15 V). Condensador de sortida de 25 V: no apujar-ho */
#define PSU_FULL     4096u      /* mitjana del 100 % */
#define PSU_DUTY_MAX 2290u      /* 56 %: uns 21 V, passi el que passi */
#define PSU_RAMP     1000u      /* puja 1 V cada 200 ms */
#define PSU_OVER     1500u      /* 1,5 V de mes... */
#define PSU_OVER_N   25u        /* ...5 s sense baixar: Er3. Sense carrega la sortida baixa a poc a poc */
#define PSU_MA_MAX   2050u      /* 2 A, com l'original... */
#define PSU_MA_N     50u        /* ...durant 50 ms */
#define PSU_MA_FAST  3000u      /* curt: 3 A... */
#define PSU_FAST_N   3u         /* ...durant 3 ms */
#define PSU_OFF_N    15u        /* desconnectada 3 s, i torna a provar */
#define PSU_LOW_N    5u         /* 1 s sense arribar a la consigna: avis, no talla */
enum { PE_OK, PE_OVER = 3, PE_VREF = 7, PE_START = 10 };

typedef struct { uint32_t duty, err, mv, over_n, best, off_n, low_n, low_mv; } psu_t;

static uint32_t psu_ma(uint32_t raw, uint32_t vref) { return raw <= 3u || vref == 0u ? 0u : (raw * 2u + 3u) * 867u / (vref * 2u); }
/* Una mostra cada ms. true = massa corrent, cal tallar ara mateix. */
static bool psu_fast(uint32_t raw, uint32_t vref)
{
    static uint32_t n, nf;
    uint32_t ma = psu_ma(raw, vref);
    n  = ma > PSU_MA_MAX  ? n + 1u  : 0u;
    nf = ma > PSU_MA_FAST ? nf + 1u : 0u;
    if (n < PSU_MA_N && nf < PSU_FAST_N) { return false; }
    n = 0u; nf = 0u;
    return true;
}

/* La sortida no arriba (falta tensio d'entrada). min_mv = el punt mes baix del quadre, per veure-hi l'arrissat de 100 Hz. */
static bool psu_low(psu_t *s, uint32_t min_mv)
{
    bool rising = s->mv > s->low_mv + 100u;                    /* mentre puja, la sortida va una mica endarrerida */
    s->low_mv = s->mv;
    if (s->duty == 0u || rising || min_mv + 300u + s->mv / 32u >= s->mv) { s->low_n = 0u; }
    else if (s->low_n < PSU_LOW_N) { s->low_n++; }
    return s->low_n >= PSU_LOW_N;
}
static uint32_t psu_knob_mv(uint32_t raw)          /* 0..4095, amb una mica de marge als topalls */
{
    raw = raw < 25u ? 0u : raw - 25u;
    if (raw > 4040u) { raw = 4040u; }
    return raw * PSU_MV_MAX / 4040u;
}
/* Un pas cada 200 ms. on = DC POWER a I; out_mv = sortida mesurada (pota 13). Un error s'esborra a O. */
static void psu_step(psu_t *s, bool on, uint32_t knob, uint32_t out_mv, uint32_t vref, bool trip)
{
    s->duty = 0u;
    if (!on) { s->err = PE_OK; s->mv = 0u; s->over_n = 0u; s->off_n = 0u; return; }
    if (s->err != PE_OK) { return; }
    if (vref < 900u || vref > 1080u) { s->err = PE_VREF; return; }
    if (trip) { s->off_n = PSU_OFF_N; }
    if (s->off_n != 0u) { s->off_n--; s->mv = 0u; s->over_n = 0u; return; }   /* i despres torna a pujar des de 0 */
    uint32_t t = psu_knob_mv(knob);
    s->mv = t > s->mv + PSU_RAMP ? s->mv + PSU_RAMP : t;
    /* massa tensio i no baixa (100 mV) */
    if (out_mv <= s->mv + PSU_OVER) { s->over_n = 0u; }
    else {
        if (s->over_n == 0u || out_mv + 100u < s->best) { s->best = out_mv; s->over_n = 0u; }
        if (++s->over_n > PSU_OVER_N) { s->err = PE_OVER; return; }
    }
    /* mitjana = sortida / (7,667 x VCC), i VCC = 1200 mV x 4096 / vref: 9200 calculat, 8900 mesurat */
    uint32_t d = s->mv * vref / 8900u;
    s->duty = d > PSU_DUTY_MAX ? PSU_DUTY_MAX : d;
}
#endif
