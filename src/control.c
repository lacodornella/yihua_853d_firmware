/* ============================================================================
 *  Yihua 853D - firmware de CONTROL, PAS 4 (HC32L130J8TA, LQFP-48)
 *
 *  SOLDADOR: PB01 (pota 19) escalfa nomes a iron_write(), que nomes crida el SysTick i nomes si
 *  SOLDER es a I, no hi ha error i el main ha donat permis per a aquest quadre de 200 ms.
 *  AIRE CALENT, 230 V: PB10 (triac) i PB11 (rele) nomes a air_write(), que tambe nomes crida el
 *  SysTick, i nomes si REWORK es a I, el ventilador gira, no hi ha error i hi ha permis.
 *  Tots s'activen amb un 1 (NPN amb l'emissor a GND).
 *  FONT: PA11 (pota 32) nomes a psu_write(), des del SysTick, i nomes amb DC POWER a I i permis (psu.h).
 *
 *  Quadre de 200 ms = 10 trams de 20 ms (un periode de xarxa). El soldador nomes pot
 *  anar als 6 primers; el sensor es llegeix de 135 a 195 ms, amb el soldador apagat. L'aire pot fer servir els 10.
 *  El MOC3041 commuta al pas per zero, i trams de 20 ms donen semiones en parelles.
 *
 *  Prement INTRO 3 cops per J2 s'activa una linia d'estat cada segon.
 *
 *  Registres: hc32l13x.h (HDSC) i manual HC32L13x Rev2.1 (5.2.2, 6.2.1, 8, 21, 23, 29.4).
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>
#include "hc32l13x.h"
#include "board_config.h"
#include "iron.h"
#include "air.h"
#include "psu.h"

#define HCLK_HZ    24000000u
#define TICK_HZ    20000u               /* 50 us */
#define MS(n)      ((n) * (TICK_HZ / 1000u))

/* ------------------------------------------------------------ ajustos ----- */
#define FAN_PIN        PIN(PORT_A, 8u)  /* INVERTIT: 0 = girant, 1 = aturat (comprovat 29-12-2026) */
#define FAN_STEPS      20u              /* PWM d'1 kHz, passos del 5 % */
#define FAN_MIN        8u               /* 40 %, demanat per l'usuari */
#define FAN_KICK       MS(1000u)        /* arrencada al 100 % */
#define AIR_RAW_MIN    4060u            /* AIR al minim; al maxim llegeix 3 */
#define SENSOR_OPEN    2800u            /* desconnectats: 3016 i 2960 mesurats */
#define SHOW_SET       MS(2000u)

#define P_PORT(p)  ((p) >> 4)
#define P_BIT(p)   (1u << ((p) & 15u))
#define GPIO_REG(first, port) \
    (*(volatile uint32_t *)((uintptr_t)&M0P_GPIO->first + (port) * 0x40u))
#define GPIO_SEL(p) \
    (*(volatile uint32_t *)((uintptr_t)&M0P_GPIO->PA00_SEL + P_PORT(p) * 0x40u + ((p) & 15u) * 4u))

/* Escalfadors: tots al port B. */
#define HT_MASK(prt, n)  | (1u << (n))
#define HT_ONB(prt, n)   && ((prt) == PORT_B)
#define HEATERS_B        (0u FORBIDDEN_PINS(HT_MASK))
_Static_assert(1 FORBIDDEN_PINS(HT_ONB), "tots els escalfadors han de ser al port B");
_Static_assert(HEATERS_B == ((1u << 1) | (1u << 10) | (1u << 11)), "revisa els escalfadors");
_Static_assert(P_PORT(FAN_PIN) == PORT_A && DBG_TX_PIN == PIN(PORT_A, 9u) && DBG_RX_PIN == PIN(PORT_A, 10u) &&
               TM1640_DIN_PIN == PIN(PORT_B, 5u) && TM1640_SCLK_PIN == PIN(PORT_B, 4u), "pins mesurats");

#define IRON_PIN   PIN(PORT_B, 1u)
#define TRIAC_PIN  PIN(PORT_B, 10u)
#define RELAY_PIN  PIN(PORT_B, 11u)
static void air_write(bool relay, bool triac)                  /* mai el triac sense el rele */
{
    if (relay && triac) { GPIO_REG(PABSET, PORT_B) = P_BIT(TRIAC_PIN); }
    else                { GPIO_REG(PABCLR, PORT_B) = P_BIT(TRIAC_PIN); }
    if (relay) { GPIO_REG(PABSET, PORT_B) = P_BIT(RELAY_PIN); }
    else       { GPIO_REG(PABCLR, PORT_B) = P_BIT(RELAY_PIN); }
}

static void iron_write(bool on)
{
    if (on) { GPIO_REG(PABSET, PORT_B) = P_BIT(IRON_PIN); }
    else    { GPIO_REG(PABCLR, PORT_B) = P_BIT(IRON_PIN); }
}
static void outputs_setup(void)         /* a cada volta del main: nomes direccions */
{
    GPIO_REG(PAADS,  PORT_B) &= ~HEATERS_B;
    GPIO_REG(PAOD,   PORT_B) &= ~HEATERS_B;
    GPIO_REG(PADIR,  PORT_B) &= ~HEATERS_B;
}
#define PSU_PIN    PIN(PORT_A, 11u)     /* consigna de la font: 0 = 0 V. Flotant puja sola fins a 28 V */
#define BUZ_PIN    PIN(PORT_B, 13u)     /* pota 26 -> R81 -> Q12 -> brunzidor (confirmat 30-12-2026): 1 = corrent */
static void buz_write(bool on)
{
    if (on) { GPIO_REG(PABSET, PORT_B) = P_BIT(BUZ_PIN); }
    else    { GPIO_REG(PABCLR, PORT_B) = P_BIT(BUZ_PIN); }
}
static void psu_write(bool on)
{
    if (on) { GPIO_REG(PABSET, PORT_A) = P_BIT(PSU_PIN); }
    else    { GPIO_REG(PABCLR, PORT_A) = P_BIT(PSU_PIN); }
}
static void fan_write(bool on)
{
    if (!on) { GPIO_REG(PABSET, PORT_A) = P_BIT(FAN_PIN); }
    else    { GPIO_REG(PABCLR, PORT_A) = P_BIT(FAN_PIN); }
}

/* ----------------------------------------------------------- contactes ----- */
enum { K1, K2, K3, K4, REWORK, SOLDER, GUN, IRON, DCPOWER, TESTV, NCONT };
static const uint8_t contact_pin[NCONT] = {
    PIN(PORT_B, 6u), PIN(PORT_B, 7u), PIN(PORT_A, 12u), PIN(PORT_B, 14u),
    PIN(PORT_B, 3u), PIN(PORT_A, 15u), PIN(PORT_D, 6u), PIN(PORT_B, 2u),
    PIN(PORT_C, 13u), PIN(PORT_C, 14u),
};
static volatile uint8_t  g_closed[NCONT];       /* 1 = contacte tancat (0 V), estable 20 ms */
static volatile uint16_t g_cnt[NCONT];
static volatile uint32_t g_tick;
static volatile uint8_t  g_duty;                /* 0..FAN_STEPS */

/* Quadre de 200 ms. El main dona permis per a UN quadre concret: si s'encalla, no n'hi ha mes. */
#define SLOT       MS(20u)
#define FRAME      (10u * SLOT)
#define SLOTS_MAX  6u
#define SENSE_POS  MS(135u)             /* el triac pot seguir fins a 10 ms mes, fins al pas per zero */
#define SENSE_END  (FRAME - MS(5u))     /* 60 ms = 3 periodes de xarxa */
_Static_assert(SLOTS_MAX * 1000u == IRON_DUTY_TOP && SLOTS_MAX * SLOT + MS(12u) < SENSE_POS, "trams");
static volatile uint32_t g_pos, g_frame;
static volatile uint32_t g_slots, g_slots_frame = 0xFFFFFFFFu;
static volatile uint32_t g_air_relay, g_air_slots, g_air_cool, g_air_frame = 0xFFFFFFF0u;
static bool              g_psu_low;     /* no arriba a la consigna: V parpelleja */
static uint32_t          g_vout_min = 4095u;
static volatile bool     g_psu_buzz;    /* font tallada per massa corrent: pita */
static volatile bool     g_psu_trip;    /* massa corrent: consigna a 0 a l'instant */
static volatile uint32_t g_psu_duty, g_psu_frame = 0xFFFFFFF0u;
static volatile bool     g_fault;       /* reset pel watchdog, o ADC avariat: tot apagat */

static volatile bool     g_adc_ok = true;

void SysTick_Handler(void)
{
    static uint32_t fan_pos;
    g_tick++;
    if (++g_pos >= FRAME) { g_pos = 0u; g_frame++; }
    if (++fan_pos >= FAN_STEPS) { fan_pos = 0u; }
    uint32_t n = g_slots > SLOTS_MAX ? SLOTS_MAX : g_slots;
    iron_write(g_closed[SOLDER] && !g_fault && g_slots_frame == g_frame && g_pos < n * SLOT);
    /* Font: mitjana repartida (sigma-delta a 20 kHz), que R4 i C2 filtren */
    static uint32_t psu_acc;
    bool psu = false;
    if (g_closed[DCPOWER] && !g_psu_trip && g_psu_frame - g_frame <= 1u && g_adc_ok) {
        psu_acc += g_psu_duty > PSU_DUTY_MAX ? PSU_DUTY_MAX : g_psu_duty;
        if (psu_acc >= PSU_FULL) { psu_acc -= PSU_FULL; psu = true; }
    } else { psu_acc = 0u; }
    psu_write(psu);
    /* Avis: 2,5 kHz, 100 ms si i 100 ms no. Ona quadrada: sona tant si el brunzidor es actiu com passiu, i mai queda fix a 1 */
    buz_write(g_psu_buzz && g_closed[DCPOWER] && g_psu_frame - g_frame <= 1u && g_pos < MS(100u) && (g_tick & 4u) != 0u);
    /* Aire: el permis val tambe els ultims 5 ms del quadre anterior, perque el rele no salti */
    uint32_t ahead = g_air_frame - g_frame;
    bool relay = g_closed[REWORK] && !g_closed[GUN] && !g_fault && g_duty >= FAN_MIN && ahead <= 1u && g_air_relay;
    air_write(relay, ahead == 0u && g_pos < g_air_slots * SLOT);
    fan_write((g_closed[REWORK] || g_air_cool) && fan_pos < g_duty);
    for (uint32_t i = 0; i < NCONT; i++) {
        uint8_t c = (GPIO_REG(PAIN, P_PORT(contact_pin[i])) & P_BIT(contact_pin[i])) ? 0u : 1u;
        if (c == g_closed[i]) { g_cnt[i] = 0u; }
        else if (++g_cnt[i] >= MS(20u)) { g_cnt[i] = 0u; g_closed[i] = c; }
    }
}

/* ------------------------------------------------------- inicialitzacio ----- */
static void gpio_init(void)
{
    M0P_SYSCTRL->PERI_CLKEN_f.GPIO = 1u;
    iron_write(false);                                         /* primer els nivells, despres la direccio */
    air_write(false, false);
    outputs_setup();
    fan_write(false);
    psu_write(false);
    buz_write(false);
    GPIO_REG(PAADS, PORT_B) &= ~P_BIT(BUZ_PIN);
    GPIO_REG(PADIR, PORT_B) &= ~P_BIT(BUZ_PIN);
    GPIO_REG(PAADS, PORT_A) &= ~P_BIT(PSU_PIN);
    GPIO_REG(PADIR, PORT_A) &= ~(P_BIT(FAN_PIN) | P_BIT(PSU_PIN));
    /* pads sense pota al LQFP-48: pull-up, com demana el fabricant */
    GPIO_REG(PAPU, PORT_C) |= 0x1FFFu;
    GPIO_REG(PAPU, PORT_D) |= 0x0034u;
    for (uint32_t i = 0; i < NCONT; i++) { GPIO_REG(PAPU, P_PORT(contact_pin[i])) |= P_BIT(contact_pin[i]); }
    GPIO_REG(PAADS, PORT_A) |= (1u << 6) | (1u << 7)           /* sensors */
                             | (1u << 0) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5);   /* VOLTAGE, TEST VOLTAGE, font i tensio del ventilador: nomes entrada, sense pulls */
    GPIO_REG(PAADS, PORT_B) |= (1u << 0);                      /* AIR */
}
static void sysctrl_unlock(void)
{
    M0P_SYSCTRL->SYSCTRL2 = 0x5A5Au;
    M0P_SYSCTRL->SYSCTRL2 = 0xA5A5u;
}
static void clock_init(void)            /* RCH intern: 4 -> 8 -> 16 -> 24 MHz */
{
    static const uint32_t trim[4] = { 0x00100C08u, 0x00100C06u, 0x00100C04u, 0x00100C00u };
    sysctrl_unlock();
    M0P_SYSCTRL->SYSCTRL0_f.HCLK_PRS = 7u;
    for (uint32_t i = 0; i < 4u; i++) { M0P_SYSCTRL->RCH_CR_f.TRIM = *(volatile uint16_t *)trim[i]; }
    sysctrl_unlock();
    M0P_SYSCTRL->SYSCTRL0_f.HCLK_PRS = 0u;
}
static void wdt_feed(void) { M0P_WDT->RST = 0x1Eu; M0P_WDT->RST = 0xE1u; }
static void wdt_start(void)             /* 205 ms, i reset (no interrupcio) */
{
    M0P_SYSCTRL->PERI_CLKEN_f.WDT = 1u;
    M0P_WDT->CON = 7u;
    wdt_feed();
}
static void wait_ticks(uint32_t n) { uint32_t t0 = g_tick; while ((g_tick - t0) <= n) { } }

/* ----------------------------------------------------------------- ADC ----- */
enum { A_IRON, A_AIR, A_KNOB, A_VREF, A_TEST, A_VOUT, A_IOUT, A_VSET, A_FANV, NADC };
static const uint8_t adc_ch[NADC] = { 6u, 7u, 8u, 29u, 2u, 3u, 4u, 0u, 5u };
static uint16_t g_adc[NADC];

static void adc_init(void)
{
    M0P_SYSCTRL->PERI_CLKEN_f.ADC = 1u;
    M0P_BGR->CR_f.BGR_EN = 1u;
    M0P_ADC->CR0 = 1u;
    wait_ticks(2);
    M0P_ADC->CR1_f.MODE  = 0u;
    M0P_ADC->CR1_f.ALIGN = 0u;
    M0P_ADC->CR0 = 1u | (3u << 2) | (3u << 9) | (1u << 11) | (3u << 12);   /* 3 MHz, ref AVCC, BUF */
}
static uint32_t adc_read(uint32_t ch)
{
    M0P_ADC->CR0_f.SGLMUX = ch;
    M0P_ADC->ICR &= ~1u;
    M0P_ADC->SGLSTART = 1u;
    uint32_t t0 = g_tick;
    while ((M0P_ADC->IFR & 1u) == 0u) { if ((g_tick - t0) > 20u) { g_adc_ok = false; return 0u; } }
    return M0P_ADC->RESULT & 0xFFFu;
}
/* Una mostra de cada canal per ms, nomes al final del quadre (escalfador apagat).
 * Torna true un cop per quadre, amb la mitjana feta, 5 ms abans que comenci el seguent. */
static bool adc_task(void)
{
    static uint32_t t_last, n, sum[NADC], done = 0xFFFFFFFFu;
    uint32_t pos, frame;
    do { frame = g_frame; pos = g_pos; } while (frame != g_frame);   /* junts: si el SysTick canvia de quadre al mig, es perdia un torn */
    if (frame == done || pos < SENSE_POS) { return false; }
    if (pos < SENSE_END) {
        if ((g_tick - t_last) < MS(1u)) { return false; }
        t_last = g_tick;
        for (uint32_t i = 0; i < NADC; i++) { (void)adc_read(adc_ch[i]); sum[i] += adc_read(adc_ch[i]); }
        n++;
        return false;
    }
    done = frame;
    bool ok = n >= 30u;                                        /* poques mostres: aquest quadre no val */
    for (uint32_t i = 0; i < NADC; i++) { if (ok) { g_adc[i] = (uint16_t)(sum[i] / n); } sum[i] = 0u; }
    n = 0u;
    return ok;
}

/* ---------------------------------------------------------------- UART ----- */
static bool g_armed;

static void uart_init(void)
{
    M0P_SYSCTRL->PERI_CLKEN_f.UART0 = 1u;
    M0P_UART0->SCON = 0u;
    M0P_UART0->SCNT = (HCLK_HZ / 8u + DBG_BAUD / 2u) / DBG_BAUD;
    M0P_UART0->SCON = (1u << 6) | (1u << 9) | (1u << 4);
    M0P_UART0->ICR  = 0u;
    GPIO_SEL(DBG_RX_PIN) = DBG_RX_AF;
}
static void uart_poll(void)             /* el TX nomes s'activa amb 3 INTRO seguits */
{
    static uint32_t enters;
    uint32_t isr = M0P_UART0->ISR;
    bool err = (isr & (1u << 2)) != 0u;
    if (err) { M0P_UART0->ICR = ~(1u << 2); }
    if ((isr & 1u) == 0u) { return; }
    uint8_t c = (uint8_t)M0P_UART0->SBUF;
    M0P_UART0->ICR = ~1u;
    enters = (!err && (c == '\r' || c == '\n')) ? enters + 1u : 0u;
    if (enters >= 3u && !g_armed) {
        GPIO_SEL(DBG_TX_PIN) = DBG_TX_AF;
        GPIO_REG(PADIR, PORT_A) &= ~P_BIT(DBG_TX_PIN);
        g_armed = true;
    }
}
static void out_c(char c)
{
    while ((M0P_UART0->ISR & (1u << 3)) == 0u) { }
    M0P_UART0->SBUF = (uint8_t)c;
}
static void out_kv(const char *k, uint32_t v)
{
    char b[10]; uint32_t n = 0;
    while (*k) { out_c(*k++); }
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) { out_c(b[--n]); }
}

/* ------------------------------------------------------------ pantalles -----
 * Segments i posicions: PINMAP.md. SEG1..SEG8 = e d punt c g f a b. */
#define S_E 0x01u
#define S_D 0x02u
#define S_DP 0x04u
#define S_C 0x08u
#define S_G 0x10u
#define S_F 0x20u
#define S_A 0x40u
#define S_B 0x80u
static const uint8_t digit7[10] = { 0xEB, 0x88, 0xD3, 0xDA, 0xB8, 0x7A, 0x7B, 0xC8, 0xFB, 0xFA };
#define CH_F     (S_A | S_E | S_F | S_G)
#define CH_ERR_E (S_A | S_D | S_E | S_F | S_G)
#define CH_R     (S_E | S_G)
#define CH_DASH  S_G
static uint8_t g_frame7[16];             /* index = GRID - 1 */
static const uint8_t pos_air[3]  = { 2, 1, 0 };
static const uint8_t pos_iron[3] = { 4, 5, 6 };
static const uint8_t pos_v[3]    = { 9, 8, 7 };
static const uint8_t pos_a[4]    = { 11, 12, 13, 14 };

static void put3(const uint8_t *pos, uint8_t a, uint8_t b, uint8_t c)
{
    g_frame7[pos[0]] = a; g_frame7[pos[1]] = b; g_frame7[pos[2]] = c;
}
static void put_num(const uint8_t *pos, uint32_t v)   /* 0..999 sencer; a partir de 1000, milers: 2.95 */
{
    bool k = v >= 1000u;
    if (k) { v /= 10u; }
    uint8_t h = digit7[(v / 100u) % 10u], t = digit7[(v / 10u) % 10u];
    if (k) { h |= S_DP; }
    else { if (v < 100u) { h = 0u; } if (v < 10u) { t = 0u; } }
    put3(pos, h, t, digit7[v % 10u]);
}
static void tm_set(uint32_t p, uint32_t v)
{
    if (v) { GPIO_REG(PABSET, PORT_B) = P_BIT(p); } else { GPIO_REG(PABCLR, PORT_B) = P_BIT(p); }
    for (uint32_t i = 0; i < 40u; i++) { __NOP(); }
}
static void tm_start(void) { tm_set(TM1640_DIN_PIN, 0u); tm_set(TM1640_SCLK_PIN, 0u); }
static void tm_stop(void)
{
    tm_set(TM1640_DIN_PIN, 0u); tm_set(TM1640_SCLK_PIN, 1u); tm_set(TM1640_DIN_PIN, 1u);
}
static void tm_byte(uint32_t v)
{
    for (uint32_t i = 0; i < 8u; i++, v >>= 1) {
        tm_set(TM1640_DIN_PIN, v & 1u);
        uart_poll();
        tm_set(TM1640_SCLK_PIN, 1u);
        tm_set(TM1640_SCLK_PIN, 0u);
    }
}
static void tm_cmd(uint32_t c) { tm_start(); tm_byte(c); tm_stop(); }
static void disp_send(void)
{
    tm_cmd(0x40u);
    tm_start(); tm_byte(0xC0u);
    for (uint32_t i = 0; i < 16u; i++) { tm_byte(g_frame7[i]); }
    tm_stop();
    tm_cmd(0x88u);
}
static void disp_init(void)
{
    uint32_t both = P_BIT(TM1640_DIN_PIN) | P_BIT(TM1640_SCLK_PIN);
    GPIO_REG(PABSET, PORT_B) = both;
    GPIO_REG(PADIR,  PORT_B) &= ~both;
}

/* -------------------------------------------------------------- control ----- */
typedef struct { uint8_t up, down; uint16_t val, lo, hi, step; uint32_t t_show; bool show; } setp_t;
static setp_t g_set[2] = {
    { K1, K2, AIR_C_START, AIR_C_OFF, AIR_C_MAX, 1u, 0u, false },             /* aire: graus */
    { K3, K4, IRON_C_START, IRON_C_MIN, IRON_C_MAX, 1u, 0u, false },          /* soldador: graus */
};
static iron_t g_iron = { .err = IE_START };                    /* si SOLDER ja es a I en arrencar, no escalfa */

/* Un cop per quadre: decideix la potencia del quadre seguent. */
static void iron_task(void)
{
    static uint32_t acc; static uint8_t tilt;
    bool moved = g_closed[IRON] != tilt || g_closed[K3] || g_closed[K4];
    tilt = g_closed[IRON];
    iron_step(&g_iron, g_closed[SOLDER] != 0u, g_adc[A_IRON], g_adc[A_VREF], g_set[1].val, moved);
    if (g_iron.duty == 0u) { acc = 0u; }
    acc += g_iron.duty;                                        /* 1000 = un tram; la resta passa al seguent */
    uint32_t n = acc / 1000u;
    acc -= n * 1000u;
    uint32_t next = g_frame + 1u;
    g_slots = n;
    g_slots_frame = next;
}

#define FANV_MV    13200u              /* 1200 mV x 11 (R95 100k, R101 10k): calculat */
static uint32_t to_mv(uint32_t raw, uint32_t k) { return g_adc[A_VREF] ? raw * k / g_adc[A_VREF] : 0u; }
static air_t g_air = { .err = IE_START };                      /* igual amb REWORK */
static void air_task(void)
{
    static uint32_t acc, knob; static uint8_t gun;
    uint32_t k = g_adc[A_KNOB], dk = k > knob ? k - knob : knob - k;
    bool moved = g_closed[GUN] != gun || g_closed[K1] || g_closed[K2] || dk > 200u;
    gun = g_closed[GUN];
    if (dk > 200u) { knob = k; }
    air_step(&g_air, g_closed[REWORK] != 0u, g_closed[GUN] != 0u, g_adc[A_AIR], g_adc[A_VREF], g_set[0].val, g_duty * (100u / FAN_STEPS),
             to_mv(g_adc[A_FANV], FANV_MV), moved);
    if (g_air.duty == 0u) { acc = 0u; }
    acc += g_air.duty;
    uint32_t n = acc / 1000u, next = g_frame + 1u;
    acc -= n * 1000u;
    g_air_cool  = g_air.cool;
    g_air_slots = n > 10u ? 10u : n;
    g_air_relay = g_air.relay;
    g_air_frame = next;
}

static void set_task(setp_t *s, uint8_t *held, uint32_t *t_rep)
{
    uint8_t k = g_closed[s->up] ? 1u : 0u;
    if (g_closed[s->down]) { k |= 2u; }
    uint32_t step = 0u;
    if (k == 3u) { k = 0u; }                                   /* tots dos alhora: res */
    if (k != *held) { *held = k; *t_rep = g_tick + MS(600u); step = k ? 1u : 0u; }
    else if (k && (int32_t)(g_tick - *t_rep) >= 0) { *t_rep = g_tick + MS(100u); step = 5u; }
    step *= s->step;
    if (step) {
        if (k == 1u) { s->val = (uint16_t)((s->val + step > s->hi) ? s->hi : s->val + step); }
        else         { s->val = (uint16_t)((s->val < s->lo + step) ? s->lo : s->val - step); }
        s->t_show = g_tick; s->show = true;
    }
    if (s->show && (g_tick - s->t_show) >= SHOW_SET) { s->show = false; }
}
static void fan_task(void)
{
    static bool running; static uint32_t t_on;
    if (!g_closed[REWORK] || g_closed[GUN] || g_fault) { g_duty = g_air_cool ? FAN_STEPS : 0u; running = false; return; }   /* refredar */
    if (!running) { running = true; t_on = g_tick; }
    if (t_on != 0xFFFFFFFFu && (g_tick - t_on) < FAN_KICK) { g_duty = FAN_STEPS; return; }
    t_on = 0xFFFFFFFFu;                                        /* arrencada feta */
    uint32_t raw = g_adc[A_KNOB] > AIR_RAW_MIN ? AIR_RAW_MIN : g_adc[A_KNOB];
    g_duty = (uint8_t)(FAN_MIN + ((AIR_RAW_MIN - raw) * (FAN_STEPS - FAN_MIN) + AIR_RAW_MIN / 2u) / AIR_RAW_MIN);
}
static void show_channel(const uint8_t *pos, const setp_t *s, bool on, uint32_t raw, uint32_t err)
{
    if (g_fault)                 { put3(pos, CH_ERR_E, CH_R, CH_R); }
    else if (s->show && s->val == AIR_C_OFF && s == &g_set[0]) { put3(pos, digit7[0], CH_F, CH_F); }   /* aire sense escalfar */
    else if (s->show)            { put_num(pos, s->val); }
    else if (!on)                { put3(pos, digit7[0], CH_F, CH_F); }
    else if (raw >= SENSOR_OPEN) { put3(pos, CH_DASH, CH_DASH, CH_DASH); }
    else if (err == IE_OFF)      { put3(pos, digit7[5], 0x3Bu, 0xBAu); }   /* SBY: aturat sol; es rearma amb SOLDER a O */
    else if (err != 0u)          { put3(pos, CH_ERR_E, CH_R, digit7[err % 10u]); }
    else                         { put_num(pos, s == &g_set[1] ? iron_raw_to_c(raw) : air_raw_to_c(raw)); }
}
/* Font i TEST VOLTAGE. mV = lectura / vref x 1200 mV x divisor: no depen de VCC. Divisors
 * calculats amb les resistencies (font 9,333; test 21). La font, corregida un -0,7 % amb el multimetre. */
#define VOUT_MV    11120u
#define TEST_MV    25200u
static psu_t g_psu = { .err = PE_START };                      /* si DC POWER ja es a I en arrencar, no dona tensio */
static void psu_task(void)
{
    psu_step(&g_psu, g_closed[DCPOWER] != 0u, g_adc[A_VSET], to_mv(g_adc[A_VOUT], VOUT_MV), g_adc[A_VREF], g_psu_trip);
    uint32_t next = g_frame + 1u;
    g_psu_duty  = g_psu.duty;
    g_psu_buzz  = g_psu.off_n != 0u;
    g_psu_low   = psu_low(&g_psu, to_mv(g_vout_min, VOUT_MV));
    g_vout_min  = 4095u;
    g_psu_frame = next;
    g_psu_trip  = false;                                       /* despres de posar la consigna a 0 */
}
static void psu_fast_task(void)                                /* corrent, cada ms */
{
    static uint32_t t_last;
    if (!g_closed[DCPOWER] || (g_tick - t_last) < MS(1u)) { return; }
    t_last = g_tick;
    (void)adc_read(4u);
    if (psu_fast(adc_read(4u), g_adc[A_VREF])) { g_psu_trip = true; }
    (void)adc_read(3u);
    uint32_t v = adc_read(3u);
    if (v < g_vout_min) { g_vout_min = v; }
}
static void put_volts(uint32_t mv)                             /* 5.03 o 12.3 */
{
    bool low = mv < 9995u;
    uint32_t v = low ? (mv + 5u) / 10u : (mv + 50u) / 100u;
    if (v > 999u) { v = 999u; }
    put3(pos_v, (uint8_t)(digit7[v / 100u] | (low ? S_DP : 0u)), (uint8_t)(digit7[(v / 10u) % 10u] | (low ? 0u : S_DP)), digit7[v % 10u]);
}
static void put_fan_volts(void)                                /* pantalla A: F24.0 */
{
    uint32_t v = to_mv(g_adc[A_FANV], FANV_MV) / 100u;
    g_frame7[pos_a[0]] = CH_F;
    put3(&pos_a[1], v >= 100u ? digit7[(v / 100u) % 10u] : 0u, digit7[(v / 10u) % 10u] | S_DP, digit7[v % 10u]);
}
static void disp_task(void)
{
    static uint32_t t_last;
    if ((g_tick - t_last) < MS(100u) || g_pos > MS(170u)) { return; }   /* mai a prop del final del quadre: hi toca regular */
    t_last = g_tick;
    for (uint32_t i = 0; i < 16u; i++) { g_frame7[i] = 0u; }
    show_channel(pos_air,  &g_set[0], g_closed[REWORK], g_adc[A_AIR], g_air.err);
    if (g_air.relay)   { g_frame7[pos_air[2]] |= S_DP; }        /* ultim punt = rele tancat */
    if (g_closed[GUN]) { g_frame7[pos_air[0]] |= S_DP; }        /* primer punt = pistola al suport (confirmat 30-12-2026) */
    show_channel(pos_iron, &g_set[1], g_closed[SOLDER], g_adc[A_IRON], g_iron.err);
    if (g_iron.sleep && g_iron.err == IE_OK) { g_frame7[pos_iron[2]] |= S_DP; }   /* punt = repos */
    bool psu_err = g_closed[DCPOWER] && g_psu.err != PE_OK;    /* un error de la font es veu sempre */
    if (g_closed[TESTV] && !psu_err) { put_volts(to_mv(g_adc[A_TEST], TEST_MV)); }     /* tensio externa; A, apagada */
    else if (g_closed[DCPOWER]) {                              /* font: V, i A en ampers: 0.175 */
        uint32_t ma = psu_ma(g_adc[A_IOUT], g_adc[A_VREF]);
        if (g_psu.err != PE_OK) { put3(pos_v, CH_ERR_E, CH_R, digit7[g_psu.err % 10u]); }
        else if (g_psu.off_n != 0u) { put3(pos_v, 0u, digit7[0], S_D | S_E | S_F); }   /* 0L: tallada per massa corrent */
        else if (!g_psu_low || (g_frame & 2u)) { put_volts(to_mv(g_adc[A_VOUT], VOUT_MV)); }   /* parpelleja si no hi arriba */
        g_frame7[pos_a[0]] = digit7[(ma / 1000u) % 10u] | S_DP;
        put3(&pos_a[1], digit7[(ma / 100u) % 10u], digit7[(ma / 10u) % 10u], digit7[ma % 10u]);
    } else if ((g_closed[REWORK] || g_closed[SOLDER]) && !g_fault) {  /* V: potencia en %; A: lectura crua. Mana l'aire si REWORK es a I */
        uint32_t raw = g_adc[A_IRON];
        put_num(pos_v, (g_closed[REWORK] ? g_air.duty : g_iron.duty) / 100u);
        if (g_closed[REWORK]) { put_fan_volts(); }
        else {
            g_frame7[pos_a[0]] = raw >= 1000u ? digit7[(raw / 1000u) % 10u] : 0u;
            put3(&pos_a[1], digit7[(raw / 100u) % 10u], digit7[(raw / 10u) % 10u], digit7[raw % 10u]);
        }
    } else { put_fan_volts(); }                                /* tot a O: tambe, per veure'l aturat */
    disp_send();
}
static void status_task(void)
{
    static uint32_t t_last;
    if (!g_armed || (g_tick - t_last) < TICK_HZ || g_pos > MS(60u)) { return; }
    t_last = g_tick;
    out_kv("REWORK=", g_closed[REWORK]);  out_kv(" SOLDER=", g_closed[SOLDER]);
    out_kv(" suport_p=", g_closed[GUN]);  out_kv(" suport_s=", g_closed[IRON]);
    out_kv(" aire=", g_adc[A_AIR]);       out_kv(" soldador=", g_adc[A_IRON]);
    out_kv(" AIR=", g_adc[A_KNOB]);       out_kv(" ref=", g_adc[A_VREF]);
    out_kv(" vent%=", g_duty * (100u / FAN_STEPS));
    out_kv(" consigna=", g_set[0].val);   out_kv("/", g_set[1].val);
    out_kv(" pot%=", g_iron.duty / 100u); out_kv(" errsold=", g_iron.err); out_kv(" repos=", g_iron.sleep);
    out_kv(" potaire%=", g_air.duty / 100u); out_kv(" erraire=", g_air.err); out_kv(" vent_mV=", to_mv(g_adc[A_FANV], FANV_MV));
    out_kv(" dc=", g_closed[DCPOWER]); out_kv(" mode_test=", g_closed[TESTV]);
    out_kv(" font_mV=", to_mv(g_adc[A_VOUT], VOUT_MV)); out_kv(" test_mV=", to_mv(g_adc[A_TEST], TEST_MV)); out_kv(" corrent=", g_adc[A_IOUT]);
    out_kv(" consigna_mV=", g_psu.mv); out_kv(" VOLTAGE=", g_adc[A_VSET]); out_kv(" errfont=", g_psu.err); out_kv(" noarriba=", g_psu_low); out_kv(" mA=", psu_ma(g_adc[A_IOUT], g_adc[A_VREF]));
    out_kv(" error=", g_fault);           out_c('\r'); out_c('\n');
}

int main(void)
{
    static uint8_t held[2]; static uint32_t t_rep[2];
    gpio_init();                        /* primer de tot: escalfadors a 0, ventilador aturat */
    wdt_start();
    *(volatile uint32_t *)0xE000ED08u = 0u;                    /* VTOR */
    uint32_t cause = M0P_RESET->RESET_FLAG;                    /* bit 0 = alimentacio, bit 3 = watchdog */
    M0P_RESET->RESET_FLAG = 0u;
    g_fault = (cause & 1u) == 0u && (cause & (1u << 3)) != 0u;
    if (g_fault) { g_iron.err = IE_WDT; }
    clock_init();
    (void)SysTick_Config(HCLK_HZ / TICK_HZ);
    uart_init();
    adc_init();
    disp_init();
    for (uint32_t i = 0; i < 16u; i++) { g_frame7[i] = 0xFFu; } /* tot ences 1 s */
    disp_send();
    uint32_t t0 = g_tick;
    while ((g_tick - t0) < TICK_HZ) { wdt_feed(); outputs_setup(); uart_poll(); (void)adc_task(); }

    uint32_t last = g_tick;
    for (;;) {
        outputs_setup();
        if (g_tick != last) { last = g_tick; wdt_feed(); }     /* nomes si el SysTick tambe va */
        uart_poll();
        psu_fast_task();
        if (adc_task()) { iron_task(); air_task(); psu_task(); }
        if (!g_adc_ok) { g_fault = true; }
        else if (g_fault && !g_closed[REWORK] && !g_closed[SOLDER]) { g_fault = false; }   /* tot a O: es rearma */
        for (uint32_t i = 0; i < 2u; i++) { set_task(&g_set[i], &held[i], &t_rep[i]); }
        fan_task();
        disp_task();
        status_task();
    }
}
