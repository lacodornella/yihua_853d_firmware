/* ============================================================================
 *  Yihua 853D - firmware de DIAGNOSTIC de pins (HC32L130J8TA, LQFP-48)
 *
 *  SEGURETAT
 *   - Tots els GPIO son entrades. L'unic que pot arribar a ser sortida es
 *     DBG_TX_PIN, i nomes despres de rebre 3 INTRO seguits i sense errors
 *     per DBG_RX_PIN (prova que la UART configurada es la del connector).
 *   - Els unics pull-ups per defecte son els de BUTTON_PINS i SWITCH_PINS, tots
 *     contactes mesurats.
 *     La prova de pulls nomes es fa si es demana i es confirma: un pull-up pot
 *     fer conduir el transistor o optotriac d'un escalfador.
 *   - PA13/PA14 (SWD) no es toquen mai.
 *   - FORBIDDEN_PINS (board_config.h): entrada flotant sempre. Tot canvi de
 *     direccio, pull, analogic, funcio o nivell passa per les funcions pin_*,
 *     que no fan res amb aquests pins.
 *   - NODRIVE_PINS: igual, pero l'ADC si que els pot llegir.
 *   - Excepcio opcional: amb DISPLAY=1 (0 per defecte) DIN i SCLK del TM1640B
 *     (PB05 i PB04, mesurats) son sortides des de l'arrencada.
 *
 *  Registres: hc32l13x.h (HDSC). Sequencies: manual d'usuari HC32L13x Rev2.1,
 *  cap. 5.2.2 (rellotge), 8.4 (GPIO), 23 (UART) i 29.4 (ADC).
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>
#include "hc32l13x.h"
#include "board_config.h"

#define HCLK_HZ   24000000u
#define TICK_HZ   20000u                /* mostreig de tots els ports: 50 us */

/* --------------------------------------------------------------- pins ----- */
typedef struct { uint8_t pin, leg; int8_t ain; } pin_t;

/* Potes del LQFP-48 i canals AIN: datasheet HC32L13x Rev2.1, 3.1 i 3.2.
 * PA13 (34) i PA14 (37) no hi son expressament: queden com a SWD. */
static const pin_t pins[] = {
    { PIN(PORT_C,13u),  2, -1 }, { PIN(PORT_C,14u),  3, -1 }, { PIN(PORT_C,15u),  4, -1 },
    { PIN(PORT_D, 0u),  5, -1 }, { PIN(PORT_D, 1u),  6, -1 },
    { PIN(PORT_A, 0u), 10,  0 }, { PIN(PORT_A, 1u), 11,  1 }, { PIN(PORT_A, 2u), 12,  2 },
    { PIN(PORT_A, 3u), 13,  3 }, { PIN(PORT_A, 4u), 14,  4 }, { PIN(PORT_A, 5u), 15,  5 },
    { PIN(PORT_A, 6u), 16,  6 }, { PIN(PORT_A, 7u), 17,  7 },
    { PIN(PORT_B, 0u), 18,  8 }, { PIN(PORT_B, 1u), 19,  9 }, { PIN(PORT_B, 2u), 20, 16 },
    { PIN(PORT_B,10u), 21, 17 }, { PIN(PORT_B,11u), 22, 18 },
    { PIN(PORT_B,12u), 25, 19 }, { PIN(PORT_B,13u), 26, 20 }, { PIN(PORT_B,14u), 27, 21 },
    { PIN(PORT_B,15u), 28, 22 },
    { PIN(PORT_A, 8u), 29, -1 }, { PIN(PORT_A, 9u), 30, -1 }, { PIN(PORT_A,10u), 31, -1 },
    { PIN(PORT_A,11u), 32, -1 }, { PIN(PORT_A,12u), 33, -1 },
    { PIN(PORT_D, 6u), 35, -1 }, { PIN(PORT_D, 7u), 36, -1 },
    { PIN(PORT_A,15u), 38, -1 },
    { PIN(PORT_B, 3u), 39, -1 }, { PIN(PORT_B, 4u), 40, -1 }, { PIN(PORT_B, 5u), 41, -1 },
    { PIN(PORT_B, 6u), 42, -1 }, { PIN(PORT_B, 7u), 43, -1 },
    { PIN(PORT_D, 3u), 44, -1 },        /* BOOT0 */
    { PIN(PORT_B, 8u), 45, -1 }, { PIN(PORT_B, 9u), 46, -1 },
};
#define NPINS (sizeof pins / sizeof pins[0])

#define ADC_CH_VREF1P2 29u              /* AdcVref1_2Input */

/* Pads sense pota al LQFP-48 (PC00-12, PD02/04/05): el fabricant demana
 * entrada amb pull-up (_HidePinInit de system_hc32l13x.c). */
#define HIDDEN_C 0x1FFFu
#define HIDDEN_D 0x0034u
#define SWD_A    ((1u << 13) | (1u << 14))

#define P_PORT(p) ((p) >> 4)
#define P_BIT(p)  (1u << ((p) & 15u))

_Static_assert(DBG_TX_PIN != DBG_RX_PIN, "TX i RX no poden ser el mateix pin");
_Static_assert(DBG_TX_PIN != PIN(PORT_A,13u) && DBG_TX_PIN != PIN(PORT_A,14u) &&
               DBG_RX_PIN != PIN(PORT_A,13u) && DBG_RX_PIN != PIN(PORT_A,14u),
               "PA13/PA14 son el SWD");
_Static_assert(DBG_TX_AF >= 1u && DBG_TX_AF <= 7u && DBG_RX_AF >= 1u && DBG_RX_AF <= 7u,
               "funcio alternativa fora de rang");
#if DISPLAY
_Static_assert(TM1640_DIN_PIN == PIN(PORT_B,5u) && TM1640_SCLK_PIN == PIN(PORT_B,4u),
               "DISPLAY nomes esta permes als pins mesurats PB05/PB04");
#endif

#if DBG_UART_INSTANCE == 0
#define DBG_UART M0P_UART0
#elif DBG_UART_INSTANCE == 1
#define DBG_UART M0P_UART1
#else
#error "DBG_UART_INSTANCE ha de ser 0 o 1"
#endif

/* Els registres de cada port estan separats 0x40 (GpioPortA..D de gpio.h). */
#define GPIO_REG(first, port) \
    (*(volatile uint32_t *)((uintptr_t)&M0P_GPIO->first + (port) * 0x40u))
#define GPIO_SEL(p) \
    (*(volatile uint32_t *)((uintptr_t)&M0P_GPIO->PA00_SEL + P_PORT(p) * 0x40u + ((p) & 15u) * 4u))

/* -------------------------------------------------- acces protegit a pins ---
 * Fora d'aqui i de gpio_init/dir_guard (que nomes posen ENTRADES) ningu no
 * escriu cap registre de configuracio o de sortida dels GPIO. */
#define FB_MASK(prt, n)    | ((prt) == FB_PORT ? (1u << (n)) : 0u)
#define FB_NOT_TX(prt, n)  && (PIN(prt, n) != DBG_TX_PIN)
#define FB_NOT_RX(prt, n)  && (PIN(prt, n) != DBG_RX_PIN)
#define FB_NOT_DIN(prt, n) && (PIN(prt, n) != TM1640_DIN_PIN)
#define FB_NOT_CLK(prt, n) && (PIN(prt, n) != TM1640_SCLK_PIN)
_Static_assert(1 FORBIDDEN_PINS(FB_NOT_TX) FORBIDDEN_PINS(FB_NOT_RX)
                 FORBIDDEN_PINS(FB_NOT_DIN) FORBIDDEN_PINS(FB_NOT_CLK)
                 NODRIVE_PINS(FB_NOT_TX) NODRIVE_PINS(FB_NOT_RX)
                 NODRIVE_PINS(FB_NOT_DIN) NODRIVE_PINS(FB_NOT_CLK),
               "un pin protegit esta assignat a la UART o al TM1640B");

/* Un boto (que porta pull-up) no pot ser un pin protegit, ni la UART ni el display. */
#define BT_MASK(prt, n, name)   | ((prt) == FB_PORT ? (1u << (n)) : 0u)
#define BT_FREE(prt, n, name)   && (PIN(prt, n) != DBG_TX_PIN) && (PIN(prt, n) != DBG_RX_PIN) \
                             && (PIN(prt, n) != TM1640_DIN_PIN) && (PIN(prt, n) != TM1640_SCLK_PIN) \
                             && (PIN(prt, n) != PIN(PORT_A,13u)) && (PIN(prt, n) != PIN(PORT_A,14u))
#define FB_BITMAP(prt, n)    | (1ull << PIN(prt, n))
#define BT_BITMAP(prt, n, name) | (1ull << PIN(prt, n))
_Static_assert(1 BUTTON_PINS(BT_FREE) SWITCH_PINS(BT_FREE), "un boto esta assignat a la UART, al TM1640B o al SWD");
_Static_assert(((0ull BUTTON_PINS(BT_BITMAP) SWITCH_PINS(BT_BITMAP)) & (0ull FORBIDDEN_PINS(FB_BITMAP) NODRIVE_PINS(FB_BITMAP))) == 0ull,
               "un boto (amb pull-up) es un pin protegit");

static uint32_t forbidden_mask(uint32_t FB_PORT) { return 0u FORBIDDEN_PINS(FB_MASK); }
static uint32_t nodrive_only_mask(uint32_t FB_PORT) { return 0u NODRIVE_PINS(FB_MASK); }
static uint32_t nodrive_mask(uint32_t port) { return forbidden_mask(port) | nodrive_only_mask(port); }
/* forbidden: ni ADC. nodrive (inclou els forbidden): ni sortida, ni pulls, ni funcio. */
static bool     forbidden(uint32_t p) { return (forbidden_mask(P_PORT(p)) & P_BIT(p)) != 0u; }
static bool     nodrive(uint32_t p)   { return (nodrive_mask(P_PORT(p)) & P_BIT(p)) != 0u; }

static uint32_t button_mask(uint32_t FB_PORT) { return 0u BUTTON_PINS(BT_MASK); }
static uint32_t switch_mask(uint32_t FB_PORT) { return 0u SWITCH_PINS(BT_MASK); }
static bool     is_switch(uint32_t p) { return (switch_mask(P_PORT(p)) & P_BIT(p)) != 0u; }
/* contacte = boto o interruptor: te pull-up i avisos propis, filtrats */
static bool     is_contact(uint32_t p) { return is_switch(p) || (button_mask(P_PORT(p)) & P_BIT(p)) != 0u; }

typedef enum { PULL_NONE, PULL_UP, PULL_DOWN } pull_t;

static void pin_pull(uint32_t p, pull_t pull)
{
    if (nodrive(p)) { return; }
    uint32_t port = P_PORT(p), bit = P_BIT(p);
    GPIO_REG(PAPU, port) &= ~bit;
    GPIO_REG(PAPD, port) &= ~bit;
    if (pull == PULL_UP)   { GPIO_REG(PAPU, port) |= bit; }
    if (pull == PULL_DOWN) { GPIO_REG(PAPD, port) |= bit; }
}
static void pin_analog(uint32_t p, bool on)
{
    if (forbidden(p)) { return; }
    if (on) { GPIO_REG(PAADS, P_PORT(p)) |= P_BIT(p); }
    else    { GPIO_REG(PAADS, P_PORT(p)) &= ~P_BIT(p); }
}
static void pin_func(uint32_t p, uint32_t af)
{
    if (nodrive(p) || is_contact(p)) { return; }
    GPIO_SEL(p) = af;
}
static void pin_output(uint32_t p, bool on)   /* on=false: torna a entrada */
{
    if (nodrive(p) || is_contact(p)) { return; }
    if (on) {
        GPIO_REG(PADR,  P_PORT(p)) |= P_BIT(p);                /* poca corrent */
        GPIO_REG(PADIR, P_PORT(p)) &= ~P_BIT(p);
    } else {
        GPIO_REG(PADIR, P_PORT(p)) |= P_BIT(p);
    }
}
#if DISPLAY
static void pin_write(uint32_t p, uint32_t v)
{
    if (nodrive(p) || is_contact(p)) { return; }
    if (v) { GPIO_REG(PABSET, P_PORT(p)) = P_BIT(p); }
    else   { GPIO_REG(PABCLR, P_PORT(p)) = P_BIT(p); }
}
#endif

/* ----------------------------------------------------------- mostreig ----- */
#define EVQ_LEN      64u                /* potencia de 2 */
#define EV_PER_SEC   4u                 /* canvis per pin i segon que s'imprimeixen */
#define EV_BUTTON    0x80u              /* marca d'event de boto, ja filtrat */
#define DEBOUNCE     (TICK_HZ / 50u)    /* 20 ms estable */
typedef struct { uint32_t t; uint8_t pin, level; } ev_t;

static volatile uint32_t g_tick;
static volatile uint16_t g_mask[4];     /* pins vigilats ara mateix */
static volatile uint16_t g_prev[4];
static volatile uint16_t g_rise[64], g_fall[64];
static volatile uint8_t  g_evbudget[64];
static ev_t g_evq[EVQ_LEN];
static volatile uint32_t g_evw, g_evr;

typedef struct { uint8_t pin; const char *name; } btn_t;
#define BT_ENTRY(prt, n, name) { PIN(prt, n), name },
static const btn_t buttons[] = { BUTTON_PINS(BT_ENTRY) SWITCH_PINS(BT_ENTRY) };
#define NBUTTONS (sizeof buttons / sizeof buttons[0])
static volatile uint16_t g_btncnt[NBUTTONS];
static volatile uint8_t  g_btnlvl[NBUTTONS];    /* nivell ja filtrat */

static void ev_push(uint32_t pin, uint32_t level)
{
    if ((g_evw - g_evr) >= EVQ_LEN) { return; }
    ev_t *e = &g_evq[g_evw % EVQ_LEN];
    e->t = g_tick; e->pin = (uint8_t)pin; e->level = (uint8_t)level;
    g_evw++;
}
/* Un canvi de boto nomes compta si dura 20 ms seguits. */
static void buttons_tick(void)
{
    for (uint32_t i = 0; i < NBUTTONS; i++) {
        uint32_t port = P_PORT(buttons[i].pin), bit = P_BIT(buttons[i].pin);
        uint32_t lvl = (GPIO_REG(PAIN, port) & bit) ? 1u : 0u;
        if ((g_mask[port] & bit) == 0u || lvl == g_btnlvl[i]) { g_btncnt[i] = 0u; continue; }
        if (++g_btncnt[i] >= DEBOUNCE) {
            g_btncnt[i] = 0u; g_btnlvl[i] = (uint8_t)lvl;
            ev_push(buttons[i].pin, EV_BUTTON | lvl);
        }
    }
}

void SysTick_Handler(void)
{
    g_tick++;
    for (uint32_t port = 0; port < 4u; port++) {
        uint32_t now  = GPIO_REG(PAIN, port);
        uint32_t mask = g_mask[port];
        uint32_t diff = (now ^ g_prev[port]) & mask;
        if (diff == 0u) { continue; }
        g_prev[port] = (uint16_t)((g_prev[port] & ~mask) | (now & mask));
        for (uint32_t b = 0; diff != 0u; b++, diff >>= 1) {
            if ((diff & 1u) == 0u) { continue; }
            uint32_t p = PIN(port, b), lvl = (now >> b) & 1u;
            if (lvl) { g_rise[p]++; } else { g_fall[p]++; }
            if (g_evbudget[p] != 0u) { g_evbudget[p]--; ev_push(p, lvl); }
        }
    }
    buttons_tick();
}

static void wait_ticks(uint32_t n)
{
    uint32_t t0 = g_tick;
    while ((g_tick - t0) <= n) { }      /* com a minim n periodes sencers */
}

/* Deixa de vigilar un pin mentre se'l mesura, perque no compti flancs falsos. */
static void watch_off(uint32_t p)
{
    __disable_irq();
    g_mask[P_PORT(p)] &= (uint16_t)~P_BIT(p);
    __enable_irq();
}
static void watch_on(uint32_t p)
{
    uint32_t port = P_PORT(p), bit = P_BIT(p);
    __disable_irq();
    g_prev[port] = (uint16_t)((g_prev[port] & ~bit) | (GPIO_REG(PAIN, port) & bit));
    g_mask[port] |= (uint16_t)bit;
    __enable_irq();
}

/* ---------------------------------------------------------------- UART ----- */
static bool     g_armed;                /* TX activat */
static uint32_t g_enters;
static volatile uint8_t g_rxq[16];
static uint32_t g_rxw, g_rxr;

static void uart_init(void)
{
    DBG_UART->SCON = 0u;
    DBG_UART->SCNT = (HCLK_HZ / 8u + DBG_BAUD / 2u) / DBG_BAUD;
    /* mode 1 (8N1), sobremostreig 8, REN = recepcio i transmissio */
    DBG_UART->SCON = (1u << 6) | (1u << 9) | (1u << 4);
    DBG_UART->ICR  = 0u;
    pin_func(DBG_RX_PIN, DBG_RX_AF);    /* continua sent entrada */
}

/* UNIC lloc on un pin passa a sortida (tret de disp_init, mes avall). */
static void uart_arm_tx(void)
{
    pin_func(DBG_TX_PIN, DBG_TX_AF);
    pin_output(DBG_TX_PIN, true);
    g_armed = true;
}

static void uart_poll_rx(void)
{
    uint32_t isr = DBG_UART->ISR;
    bool     err = (isr & (1u << 2)) != 0u;                    /* FE */
    if (err) { DBG_UART->ICR = ~(1u << 2); }
    if ((isr & 1u) == 0u) {                                    /* RC */
        if (err) { g_enters = 0u; }
        return;
    }
    uint8_t c = (uint8_t)DBG_UART->SBUF;
    DBG_UART->ICR = ~1u;
    if (!g_armed) {
        g_enters = (!err && (c == '\r' || c == '\n')) ? g_enters + 1u : 0u;
    } else if (!err && (g_rxw - g_rxr) < sizeof g_rxq) {
        g_rxq[g_rxw++ % sizeof g_rxq] = c;
    }
}

static int uart_getc(void)
{
    uart_poll_rx();
    return (g_rxw == g_rxr) ? -1 : (int)g_rxq[g_rxr++ % sizeof g_rxq];
}

static void out_c(char c)
{
    if (!g_armed) { return; }
    while ((DBG_UART->ISR & (1u << 3)) == 0u) { uart_poll_rx(); }   /* TXE */
    DBG_UART->SBUF = (uint8_t)c;
    uart_poll_rx();
}
static void out_s(const char *s) { while (*s) { out_c(*s++); } }
static void out_nl(void)         { out_s("\r\n"); }
static void out_u(uint32_t v, uint32_t width, char pad)
{
    char b[10]; uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (width > n) { out_c(pad); width--; }
    while (n) { out_c(b[--n]); }
}
static void out_name(uint32_t p)
{
    out_c('P'); out_c((char)('A' + P_PORT(p))); out_u(p & 15u, 2, '0');
}
static uint32_t leg_of(uint32_t p)
{
    for (uint32_t i = 0; i < NPINS; i++) { if (pins[i].pin == p) { return pins[i].leg; } }
    return 0u;
}
static void out_pin(uint32_t p)         /* "PB03 (pota 39)" */
{
    out_name(p); out_s(" (pota "); out_u(leg_of(p), 2, ' '); out_c(')');
}
#define LB_CASE(prt, n, txt) case PIN(prt, n): out_s("  [" txt "]"); break;
static void out_label(uint32_t p)
{
    switch (p) { PIN_LABELS(LB_CASE) default: break; }
}
/* pins que ja fa servir el programa: UART i, amb DISPLAY=1, el TM1640B */
static bool is_used(uint32_t p)
{
#if DISPLAY
    if (p == TM1640_DIN_PIN || p == TM1640_SCLK_PIN) { return true; }
#endif
    return p == DBG_TX_PIN || p == DBG_RX_PIN;
}

/* ------------------------------------------------------- inicialitzacio ----- */
static void sysctrl_unlock(void)
{
    M0P_SYSCTRL->SYSCTRL2 = 0x5A5Au;
    M0P_SYSCTRL->SYSCTRL2 = 0xA5A5u;
}
static void rch_trim(uint32_t addr)     /* valors de fabrica del RCH */
{
    M0P_SYSCTRL->RCH_CR_f.TRIM = *(volatile uint16_t *)addr;
}
static void clock_init(void)            /* RCH intern: 4 -> 8 -> 16 -> 24 MHz */
{
    sysctrl_unlock();
    M0P_SYSCTRL->SYSCTRL0_f.HCLK_PRS = 7u;
    rch_trim(0x00100C08u);
    rch_trim(0x00100C06u);
    rch_trim(0x00100C04u);
    rch_trim(0x00100C00u);
    sysctrl_unlock();
    M0P_SYSCTRL->SYSCTRL0_f.HCLK_PRS = 0u;
}

static void gpio_init(void)
{
    static const uint32_t hidden[4] = { 0u, 0u, HIDDEN_C, HIDDEN_D };
    for (uint32_t port = 0; port < 4u; port++) {
        uint32_t keep = (port == PORT_A) ? SWD_A : 0u;
        uint32_t pull = (hidden[port] | button_mask(port)) & ~nodrive_mask(port);
        GPIO_REG(PADIR, port) |= 0xFFFFu & ~keep;              /* 1 = entrada */
        GPIO_REG(PAADS, port) &= keep;                         /* digital     */
        GPIO_REG(PAPD,  port) &= keep;
        GPIO_REG(PAPU,  port)  = (GPIO_REG(PAPU, port) & keep) | pull;
    }
    for (uint32_t i = 0; i < NPINS; i++) { GPIO_SEL(pins[i].pin) = 0u; }   /* 0 = GPIO */
}

/* Tots els pins, tret del TX activat, del SWD i del TM1640B (DISPLAY=1), han de ser entrada. */
static bool dir_guard(void)
{
    bool ok = true;
    for (uint32_t port = 0; port < 4u; port++) {
        uint32_t want = 0xFFFFu;
        if (port == PORT_A) { want &= ~SWD_A; }
        if (port == PORT_D) { want &= 0x00FFu; }
        if (g_armed && port == P_PORT(DBG_TX_PIN)) { want &= ~P_BIT(DBG_TX_PIN); }
#if DISPLAY
        if (port == PORT_B) { want &= ~(P_BIT(TM1640_DIN_PIN) | P_BIT(TM1640_SCLK_PIN)); }
#endif
        if ((GPIO_REG(PADIR, port) & want) != want) {
            GPIO_REG(PADIR, port) |= want;
            ok = false;
        }
    }
    return ok;
}

/* ----------------------------------------------------------------- ADC ----- */
static bool g_adc_ok;

static void adc_init(void)
{
    M0P_BGR->CR_f.BGR_EN = 1u;
    M0P_ADC->CR0 = 1u;                                         /* EN */
    wait_ticks(2);                                             /* >= 20 us */
    M0P_ADC->CR1_f.MODE  = 0u;                                 /* conversio unica */
    M0P_ADC->CR1_f.ALIGN = 0u;
    /* PCLK/8 = 3 MHz, ref = AVCC, BUF actiu (<= 200 ksps), 12 cicles de mostra */
    M0P_ADC->CR0 = 1u | (3u << 2) | (3u << 9) | (1u << 11) | (3u << 12);
    g_adc_ok = true;
}
static uint32_t adc_read(uint32_t ch)
{
    M0P_ADC->CR0_f.SGLMUX = ch;
    M0P_ADC->ICR &= ~1u;                                       /* SGLIC */
    M0P_ADC->SGLSTART = 1u;
    uint32_t t0 = g_tick;
    while ((M0P_ADC->IFR & 1u) == 0u) {
        if ((g_tick - t0) > 20u) { g_adc_ok = false; return 0u; }
    }
    return M0P_ADC->RESULT & 0xFFFu;
}
/* 64 mostres en ~20 ms: un periode de xarxa sencer, per veure'n l'arrissat. */
static void adc_measure(uint32_t ch, uint32_t *avg, uint32_t *lo, uint32_t *hi)
{
    uint32_t sum = 0; *lo = 0xFFFu; *hi = 0u;
    (void)adc_read(ch);
    for (uint32_t i = 0; i < 64u; i++) {
        uint32_t v = adc_read(ch);
        sum += v;
        if (v < *lo) { *lo = v; }
        if (v > *hi) { *hi = v; }
        wait_ticks(5);
    }
    *avg = (sum + 32u) / 64u;
}
static void out_adc(uint32_t avg, uint32_t lo, uint32_t hi)
{
    out_u(avg, 5, ' '); out_s("   min "); out_u(lo, 4, ' ');
    out_s("  max "); out_u(hi, 4, ' ');
}
static void cmd_adc(void)
{
    uint32_t avg, lo, hi;
    g_adc_ok = true;
    out_s("\r\n--- ADC, valor cru 0..4095 (4095 = tensio d'alimentacio del micro) ---\r\n");
    for (uint32_t i = 0; i < NPINS && g_adc_ok; i++) {
        uint32_t p = pins[i].pin;
        if (pins[i].ain < 0 || is_used(p)) { continue; }
        if (forbidden(p)) { out_pin(p); out_s("  no es mesura"); out_label(p); out_nl(); continue; }
        if (is_contact(p) && !is_switch(p)) { continue; }       /* boto: no val la pena */
        watch_off(p);
        pin_analog(p, true);
        wait_ticks(1);
        adc_measure((uint32_t)pins[i].ain, &avg, &lo, &hi);
        pin_analog(p, false);
        wait_ticks(is_contact(p) ? 600u : 1u);                 /* el pull-up recupera el nivell */
        watch_on(p);
        out_pin(p); out_adc(avg, lo, hi); out_label(p);
        if (is_contact(p)) { out_s("  (mesurat sense pull-up)"); }
        out_nl();
    }
    if (g_adc_ok) {
        adc_measure(ADC_CH_VREF1P2, &avg, &lo, &hi);
        out_s("Ref. interna 1,2 V"); out_adc(avg, lo, hi);
        out_s("   (VCC aprox = 1,2 x 4095 / valor)\r\n");
    }
    if (!g_adc_ok) { out_s("ERROR: l'ADC no respon\r\n"); }
}

/* -------------------------------------------------------------- ordres ----- */
static void cmd_help(void)
{
    out_s("\r\n=== Yihua 853D - diagnostic de pins ===\r\n"
#if DISPLAY
          "Tots els pins son entrades (tret del TX d'aquesta UART i del display).\r\n"
#else
          "Tots els pins son entrades (tret del TX d'aquesta UART).\r\n"
#endif
          "  e  estat de tots els pins\r\n"
          "  a  lectura ADC\r\n"
          "  m  ADC cada segon, si/no\r\n"
          "  c  avisos de canvis i botons: ja estan ACTIVATS; c els atura o els torna a activar\r\n"
          "  p  prova pull-up/pull-down (demana confirmacio)\r\n"
#if DISPLAY
          "  d  canvia la pantalla: numeros de posicio, SEG1..SEG8 un per un, tot ences\r\n"
#endif
          "  h  aquesta ajuda\r\n");
}
static void cmd_state(void)
{
    out_s("\r\n--- Estat dels pins ---\r\n");
    for (uint32_t i = 0; i < NPINS; i++) {
        uint32_t p = pins[i].pin;
        out_pin(p); out_s("  ");
        if (is_used(p)) { out_c('-'); }
        else { out_c((GPIO_REG(PAIN, P_PORT(p)) & P_BIT(p)) ? '1' : '0'); }
        out_label(p); out_nl();
    }
    out_s("PA13 (pota 34) i PA14 (pota 37): SWD, no es llegeixen\r\n");
}

/* 0 = sempre 0, 1 = sempre 1, 2 = canvia */
static uint32_t sample_level(uint32_t p)
{
    uint32_t ones = 0;
    for (uint32_t i = 0; i < 8u; i++) {
        if (GPIO_REG(PAIN, P_PORT(p)) & P_BIT(p)) { ones++; }
        wait_ticks(4);
    }
    return ones == 0u ? 0u : (ones == 8u ? 1u : 2u);
}
/* Contactes: nivell flotant, i nivell un cop posat el pull-up intern. */
#define SW_PIN(prt, n, name) PIN(prt, n),
static const uint8_t switches[] = { SWITCH_PINS(SW_PIN) };
#define NSWITCHES (sizeof switches)
static uint8_t g_swfloat[NSWITCHES], g_swpull[NSWITCHES];

static void switches_init(void)
{
    wait_ticks(400);                                           /* 20 ms */
    for (uint32_t i = 0; i < NSWITCHES; i++) { g_swfloat[i] = (uint8_t)sample_level(switches[i]); }
    for (uint32_t i = 0; i < NSWITCHES; i++) { pin_pull(switches[i], PULL_UP); }
    wait_ticks(600);                                           /* 30 ms */
    for (uint32_t i = 0; i < NSWITCHES; i++) { g_swpull[i] = (uint8_t)sample_level(switches[i]); }
}
static void out_switches(void)
{
    static const char lv[3] = { '0', '1', '~' };
    out_s("\r\n--- Contactes en arrencar: flotant -> amb pull-up intern ---\r\n");
    for (uint32_t i = 0; i < NSWITCHES; i++) {
        uint32_t f = g_swfloat[i], u = g_swpull[i];
        out_pin(switches[i]); out_s("  "); out_c(lv[f]); out_s(" -> "); out_c(lv[u]); out_s("  ");
        if      (f == 2u || u == 2u) { out_s("inestable"); }
        else if (f == 0u && u == 1u) { out_s("CANVIA: la placa no el fixa (sense pull-up propi)"); }
        else if (f == 0u && u == 0u) { out_s("no canvia: tancat a GND, o pull-down de la placa"); }
        else if (f == 1u && u == 1u) { out_s("no canvia: pull-up de la placa, o flotava alt (no se sap)"); }
        else                         { out_s("ha canviat durant la prova"); }
        out_label(switches[i]); out_nl();
    }
}
static void cmd_pulls(void)
{
    static const char lv[3] = { '0', '1', '~' };
    out_s("\r\n*** ATENCIO ***\r\n"
          "Un pull-up intern pot fer conduir el transistor o l'optotriac d'un\r\n"
          "escalfador. Fes-ho NOMES amb la xarxa DESCONNECTADA o amb la pistola i\r\n"
          "el soldador desendollats de la placa.\r\n"
          "Escriu S (majuscula) en 15 s per continuar: ");
    uint32_t t0 = g_tick; int c;
    do {
        c = uart_getc();
        if (c == '\r' || c == '\n') { c = -1; }
    } while (c < 0 && (g_tick - t0) < 15u * TICK_HZ);
    if (c != 'S') { out_s("cancel.lat\r\n"); return; }

    out_s("\r\n--- Pull-up / pull-down, un pin cada vegada ---\r\n");
    for (uint32_t i = 0; i < NPINS; i++) {
        uint32_t p = pins[i].pin;
        if (is_used(p)) { continue; }
        if (nodrive(p)) { out_pin(p); out_s("  no es prova"); out_label(p); out_nl(); continue; }
        watch_off(p);
        pin_pull(p, PULL_UP);   wait_ticks(40);                /* 2 ms */
        uint32_t up = sample_level(p);
        pin_pull(p, PULL_DOWN); wait_ticks(40);
        uint32_t dn = sample_level(p);
        pin_pull(p, is_contact(p) ? PULL_UP : PULL_NONE);
        wait_ticks(is_contact(p) ? 400u : 40u);
        watch_on(p);

        out_pin(p);
        out_s("  up="); out_c(lv[up]); out_s(" down="); out_c(lv[dn]); out_s("  ");
        if      (up == 1u && dn == 0u) { out_s("lliure: res extern el governa"); }
        else if (up == 1u && dn == 1u) { out_s("EXTERN ALT"); }
        else if (up == 0u && dn == 0u) { out_s("EXTERN BAIX"); }
        else                           { out_s("canviant: senyal extern"); }
        out_label(p); out_nl();
    }
}

#if DISPLAY
/* ------------------------------------------------------- TM1640B ---------
 * Protocol del datasheet TM1640B V1.2: inici = DIN baixa amb SCLK alt, final =
 * DIN puja amb SCLK alt, bit baix primer, DIN nomes canvia amb SCLK baix.
 * Temps minims 0,4-1 us; aqui n'hi ha diversos per fase. */
static void tm_delay(void) { for (uint32_t i = 0; i < 40u; i++) { __NOP(); } }
static void tm_set(uint32_t p, uint32_t v)
{
    pin_write(p, v);
    tm_delay();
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
        uart_poll_rx();                                        /* no perdre tecles */
        tm_set(TM1640_SCLK_PIN, 1u);
        tm_set(TM1640_SCLK_PIN, 0u);
    }
}
static void tm_cmd(uint32_t c) { tm_start(); tm_byte(c); tm_stop(); }

/* Pantalles: 0 = cada posicio ensenya el seu numero (GRID1 = 1 ... GRID9 = 9,
 * GRID10 = A ... GRID15 = F, GRID16 = 0); 1..8 = nomes SEG1..SEG8 a totes; 9 = tot.
 * Quan un contacte canvia, totes les posicions n'ensenyen el numero 1,5 s (ordre de
 * buttons[]), amb el punt ences si esta tancat.
 * Segments, confirmats amb una foto i K4 (29-12-2026): SEG1..SEG8 = e d punt c g f a b. */
#define SEG_DP      0x04u
#define PAGE_ALL    9u
#define SHOW_TICKS  (TICK_HZ + TICK_HZ / 2u)
static uint32_t g_page = PAGE_ALL;
static uint8_t  g_dispprev[NBUTTONS];

static void disp_render(uint32_t page, uint32_t contact)       /* contact: NBUTTONS = cap */
{
    static const uint8_t seg7[16] = { 0xEB, 0x88, 0xD3, 0xDA, 0xB8, 0x7A, 0x7B, 0xC8,
                                      0xFB, 0xFA, 0xF9, 0x3B, 0x63, 0x9B, 0x73, 0x71 };
    tm_cmd(0x40u);                                             /* adreca auto +1 */
    tm_start(); tm_byte(0xC0u);
    for (uint32_t i = 0; i < 16u; i++) {
        uint32_t v;
        if (contact < NBUTTONS)     { v = seg7[(contact + 1u) & 15u] | (g_dispprev[contact] ? 0u : SEG_DP); }
        else if (page == 0u)        { v = seg7[(i + 1u) & 15u]; }
        else if (page == PAGE_ALL)  { v = 0xFFu; }
        else                        { v = 1u << (page - 1u); }
        tm_byte(v);
    }
    tm_stop();
    tm_cmd(0x88u);                                             /* ences, brillantor 1/16: ja es veu be */
}
/* Relectura de les dues linies amb la sortida posada: detecta un curt a GND, a VCC o entre elles. */
static bool g_dispio = true;
static void disp_check(uint32_t din, uint32_t clk)
{
    tm_set(TM1640_DIN_PIN, din); tm_set(TM1640_SCLK_PIN, clk);
    uint32_t in = GPIO_REG(PAIN, PORT_B);
    if (((in & P_BIT(TM1640_DIN_PIN)) != 0u) != (din != 0u) ||
        ((in & P_BIT(TM1640_SCLK_PIN)) != 0u) != (clk != 0u)) { g_dispio = false; }
}
static void disp_init(void)
{
    pin_write(TM1640_DIN_PIN, 1u); pin_write(TM1640_SCLK_PIN, 1u);   /* repos alt */
    pin_output(TM1640_SCLK_PIN, true); pin_output(TM1640_DIN_PIN, true);
    tm_delay();
    disp_check(1u, 0u); disp_check(0u, 0u); disp_check(0u, 1u); disp_check(1u, 1u);
    for (uint32_t i = 0; i < NBUTTONS; i++) {                  /* els contactes ja es vigilen */
        uint32_t p = buttons[i].pin;
        g_btnlvl[i] = (GPIO_REG(PAIN, P_PORT(p)) & P_BIT(p)) ? 1u : 0u;
        g_dispprev[i] = g_btnlvl[i];
        watch_on(p);
    }
}
static void disp_task(void)
{
    static bool     booted;
    static uint32_t contact = NBUTTONS, t_contact, t_draw, last = 0xFFFFFFFFu;
    uint32_t now = g_tick;
    if (!booted && now >= 2u * TICK_HZ) { booted = true; if (g_page == PAGE_ALL) { g_page = 0u; } }
    for (uint32_t i = 0; i < NBUTTONS; i++) {
        uint8_t l = g_btnlvl[i];
        if (l != g_dispprev[i]) { g_dispprev[i] = l; contact = i; t_contact = now; last = 0xFFFFFFFFu; }
    }
    if (contact < NBUTTONS && (now - t_contact) >= SHOW_TICKS) { contact = NBUTTONS; }
    uint32_t id = g_page | (contact << 8);
    if (id == last && (now - t_draw) < TICK_HZ) { return; }    /* i un refresc cada segon */
    last = id; t_draw = now;
    disp_render(g_page, contact);
}
static void cmd_display(void)
{
    g_page = (g_page >= PAGE_ALL) ? 0u : g_page + 1u;
    out_s(g_dispio ? "\r\nLinies DIN i SCLK (al micro): be" : "\r\nLinies DIN i SCLK (al micro): ERROR, no segueixen la sortida");
    out_s("\r\nPantalla: ");
    if (g_page == 0u)            { out_s("numero de cada posicio (GRID1 = 1 ... GRID15 = F, GRID16 = 0)"); }
    else if (g_page == PAGE_ALL) { out_s("tots els segments"); }
    else                         { out_s("nomes SEG"); out_u(g_page, 1, ' '); }
    out_nl();
}
#endif

static void out_time(uint32_t t)
{
    out_c('['); out_u(t / TICK_HZ, 5, ' '); out_c('.');
    out_u((t % TICK_HZ) / (TICK_HZ / 1000u), 3, '0'); out_s("] ");
}
static void drain_events(bool print)
{
    while (g_evr != g_evw) {
        ev_t e = g_evq[g_evr % EVQ_LEN];
        g_evr++;
        if (!print) { continue; }
        out_time(e.t);
        if (e.level & EV_BUTTON) {
            for (uint32_t i = 0; i < NBUTTONS; i++) {
                if (buttons[i].pin == e.pin) { out_s(buttons[i].name); }
            }
            if (is_switch(e.pin)) {
                out_s((e.level & 1u) ? ": contacte obert (1)  " : ": contacte tancat (0)  ");
            } else { out_s((e.level & 1u) ? " deixat anar  (0 -> 1)  " : " premut  (1 -> 0)  "); }
            out_pin(e.pin); out_nl();
            continue;
        }
        out_pin(e.pin);
        out_s(e.level ? "  0 -> 1" : "  1 -> 0"); out_label(e.pin); out_nl();
    }
}
/* Flancs per segon dels pins amb activitat. dt = durada real de la finestra.
 * Un pin que no para (p. ex. flotant) no omple el terminal: deixa de donar canvis
 * un per un i nomes surt un resum en comencar, cada 10 s i quan s'atura. */
static void report_rates(uint32_t dt, bool print)
{
    static uint8_t busy[64];
    for (uint32_t i = 0; i < NPINS; i++) {
        uint32_t p = pins[i].pin;
        bool btn = is_contact(p);        /* els botons tenen avisos propis, filtrats */
        __disable_irq();
        uint32_t r = g_rise[p], f = g_fall[p];
        g_rise[p] = 0u; g_fall[p] = 0u;
        bool active = (r + f) > (btn ? 40u : EV_PER_SEC);
        g_evbudget[p] = (active || btn) ? 0u : EV_PER_SEC;
        __enable_irq();
        if (!active) {
            if (busy[p] != 0u && print) {
                out_s("  "); out_pin(p); out_s("  ja no canvia sense parar"); out_label(p); out_nl();
            }
            busy[p] = 0u;
            continue;
        }
        busy[p] = (busy[p] >= 10u) ? 1u : (uint8_t)(busy[p] + 1u);
        if (busy[p] != 1u || !print) { continue; }
        r = (r * TICK_HZ + dt / 2u) / dt;
        f = (f * TICK_HZ + dt / 2u) / dt;
        out_s("  "); out_pin(p); out_s("  "); out_u(r + f, 5, ' ');
        out_s(" flancs/s (pujades "); out_u(r, 1, ' ');
        out_s(", baixades "); out_u(f, 1, ' '); out_c(')');
        if (r >= 90u && r <= 110u)     { out_s("  <- ~100 Hz: possible pas per zero"); }
        else if (r >= 45u && r <= 55u) { out_s("  <- ~50 Hz: possible pas per zero"); }
        out_label(p); out_nl();
    }
}

/* ---------------------------------------------------------------- main ----- */
int main(void)
{
    *(volatile uint32_t *)0xE000ED08u = 0u;   /* VTOR, com fa l'arrencada del fabricant */
    M0P_SYSCTRL->PERI_CLKEN_f.GPIO = 1u;
    gpio_init();                        /* primer de tot: tot entrades */
    clock_init();

#if DBG_UART_INSTANCE == 0
    M0P_SYSCTRL->PERI_CLKEN_f.UART0 = 1u;
#else
    M0P_SYSCTRL->PERI_CLKEN_f.UART1 = 1u;
#endif
    M0P_SYSCTRL->PERI_CLKEN_f.ADC = 1u; /* tambe alimenta el BGR */
    uart_init();
    (void)SysTick_Config(HCLK_HZ / TICK_HZ);
    adc_init();
    switches_init();

#if DISPLAY
    disp_init();
#endif
    /* UART muda fins que arribin 3 INTRO seguits per RX. */
    while (g_enters < 3u) {
        uart_poll_rx(); (void)dir_guard();
#if DISPLAY
        disp_task();
#endif
    }
    uart_arm_tx();
    wait_ticks(20);

    for (uint32_t i = 0; i < NBUTTONS; i++) {   /* estat inicial, sense generar avis */
        g_btnlvl[i] = (GPIO_REG(PAIN, P_PORT(buttons[i].pin)) & P_BIT(buttons[i].pin)) ? 1u : 0u;
    }
    for (uint32_t i = 0; i < NPINS; i++) {
        if (!is_used(pins[i].pin)) { watch_on(pins[i].pin); }
    }
    cmd_help();
    cmd_state();
    out_switches();
    cmd_adc();
    out_s("\r\nVigilant canvis i botons (c per aturar-ho)...\r\n");

    bool show_changes = true, monitor = false;
    drain_events(false);
    for (uint32_t i = 0; i < 64u; i++) { g_rise[i] = 0u; g_fall[i] = 0u; g_evbudget[i] = is_contact(i) ? 0u : EV_PER_SEC; }
    uint32_t t_rate = g_tick;

    for (;;) {
        if (!dir_guard()) { out_s("!!! Un pin havia passat a sortida; restaurat a entrada\r\n"); }
        drain_events(show_changes);
#if DISPLAY
        disp_task();
#endif

        uint32_t dt = g_tick - t_rate;
        if (dt >= TICK_HZ) {
            t_rate += dt;
            report_rates(dt, show_changes);
            if (monitor) { cmd_adc(); }
        }
        switch (uart_getc()) {
        case 'h': case '?': cmd_help();  break;
        case 'e':           cmd_state(); break;
        case 'a':           cmd_adc();   break;
        case 'p':           cmd_pulls(); break;
#if DISPLAY
        case 'd':           cmd_display(); break;
#endif
        case 'm': monitor = !monitor;
                  out_s(monitor ? "ADC cada segon: SI\r\n" : "ADC cada segon: NO\r\n"); break;
        case 'c': show_changes = !show_changes;
                  out_s(show_changes ? "Avisos de canvis: ACTIVATS\r\n" : "Avisos de canvis: ATURATS\r\n"); break;
        default: break;
        }
    }
}
