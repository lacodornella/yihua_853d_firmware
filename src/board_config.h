/* ============================================================================
 *  CONFIGURACIO DE LA PLACA  -  l'unic fitxer que cal tocar
 * ========================================================================== */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#define PORT_A 0u
#define PORT_B 1u
#define PORT_C 2u
#define PORT_D 3u
#define PIN(port, n)  (((port) << 4) | (n))
#define PIN_UNSET     0xFFu

/* ---- PINS PROHIBITS (triacs, escalfadors) -----------------------------------
 *  Mai no seran sortida, ni tindran pull-up/pull-down, ni mode analogic, en cap
 *  versio ni ordre. Queden com a entrada digital flotant i nomes es llegeixen.
 *  (Aixo val per al diagnostic, main.c. El programa de control, control.c, els fa
 *  sortida fixada a 0 = apagat.)
 *  Per afegir-ne un:  X(PORT_x, n)  al final de la llista.
 *  MESURATS 28-12-2026:
 *      PB01 (pota 19) -> transistor -> MOC3041 -> BT137: escalfador del soldador
 *      PB10 (pota 21) -> transistor -> U14 (MOC3041): triac de l'aire calent, 230 V
 *      PB11 (pota 22) -> R56: rele de 12 V de l'aire calent, 230 V             */
#define FORBIDDEN_PINS(X) \
    X(PORT_B, 1u)         \
    X(PORT_B, 10u)        \
    X(PORT_B, 11u)

/* ---- PINS QUE NO ES GOVERNEN --------------------------------------------------
 *  Mai no seran sortida ni tindran pull-up/pull-down, en cap versio ni ordre.
 *  A diferencia de FORBIDDEN_PINS, l'ADC si que els pot llegir.
 *      PA06 (16), PA07 (17), PB00 (18): entrades analogiques, mesurades
 *      PA08 (29): control del ventilador, mesurat (sense ADC)                     */
#define NODRIVE_PINS(X) \
    X(PORT_A, 6u)       \
    X(PORT_A, 7u)       \
    X(PORT_B, 0u)       \
    X(PORT_A, 8u)

/* ---- BOTONS DEL FRONTAL --------------------------------------------------------
 *  MESURATS 28-12-2026. Entrades amb pull-up intern. Nomes aquests i SWITCH_PINS
 *  tenen pull per defecte. Se suposa que el boto connecta a GND (premut = 0).
 *  Les potes son mesurades; els noms son DEDUITS per la posicio al frontal.
 *      X(port, n, nom)                                                       */
#define BUTTON_PINS(X)  \
    X(PORT_B,  6u, "K1 (aire +)")  \
    X(PORT_B,  7u, "K2 (aire -)")  \
    X(PORT_A, 12u, "K3 (soldador +)")  \
    X(PORT_B, 14u, "K4 (soldador -)")

/* ---- INTERRUPTORS I SENSORS DE CONTACTE ----------------------------------------
 *  MESURATS 28-12-2026. En arrencar es llegeixen flotants i despres se'ls posa
 *  el pull-up intern. No se sap quin nivell vol dir "ences".
 *  PB02 (pota 20): mesurat fins a R10 (1k); la funcio es deduida. L'ADC tambe el
 *  llegeix, per si no fos un simple contacte.
 *      X(port, n, nom)                                                       */
#define SWITCH_PINS(X)  \
    X(PORT_B,  3u, "REWORK") \
    X(PORT_A, 15u, "SOLDER") \
    X(PORT_D,  7u, "AUTO/MAN") \
    X(PORT_C, 14u, "TEST VOLTAGE/OUTPUT DISPLAY") \
    X(PORT_C, 13u, "DC POWER") \
    X(PORT_D,  6u, "suport pistola") \
    X(PORT_B,  2u, "SUPORT SOLDADOR (probable)")

/* ---- ETIQUETES que surten al terminal ----------------------------------------- */
#define PIN_LABELS(X) \
    X(PORT_C, 13u, "interruptor DC POWER") \
    X(PORT_B,  3u, "interruptor REWORK") \
    X(PORT_A, 15u, "interruptor SOLDER") \
    X(PORT_D,  7u, "boto AUTO/MAN") \
    X(PORT_C, 14u, "boto TEST VOLTAGE/OUTPUT DISPLAY") \
    X(PORT_A,  6u, "temperatura soldador (probable)") \
    X(PORT_A,  7u, "temperatura aire calent") \
    X(PORT_B,  0u, "potenciometre AIR") \
    X(PORT_B,  1u, "PROTEGIT: escalfador del soldador") \
    X(PORT_B,  2u, "suport soldador (probable)") \
    X(PORT_B, 10u, "PROTEGIT: triac aire calent, 230 V") \
    X(PORT_B, 11u, "PROTEGIT: rele aire calent, 230 V") \
    X(PORT_A,  8u, "control del ventilador, no es governa") \
    X(PORT_D,  6u, "sensor del suport de la pistola") \
    X(PORT_B,  6u, "boto K1 (aire +)") \
    X(PORT_B,  7u, "boto K2 (aire -)") \
    X(PORT_A, 12u, "boto K3 (soldador +)") \
    X(PORT_B, 14u, "boto K4 (soldador -)") \
    X(PORT_B,  5u, "display TM1640B DIN") \
    X(PORT_B,  4u, "display TM1640B SCLK") \
    X(PORT_A,  9u, "UART TX diagnostic") \
    X(PORT_A, 10u, "UART RX diagnostic") \
    X(PORT_D,  3u, "BOOT0")

/* ---- UART de diagnostic (connector J2) -------------------------------------
 *  MESURAT amb continuitat (28-12-2026): J2 TXD -> pota 30, J2 RXD -> pota 31.
 *  Coincideix amb l'ISP del datasheet HC32L13x Rev2.1 (PA09/PA10):
 *      PA09 = UART0_TXD (funcio 1), pota 30 del LQFP-48
 *      PA10 = UART0_RXD (funcio 1), pota 31 del LQFP-48
 *
 *  Si cal canviar-ho: UART 0 o 1, i el numero de funcio (PSEL) de la taula
 *  3.2 del datasheet. PA13/PA14 no es poden fer servir: son el SWD.          */
#define DBG_UART_INSTANCE  0            /* 0 = UART0, 1 = UART1 */
#define DBG_TX_PIN         PIN(PORT_A, 9u)
#define DBG_TX_AF          1u
#define DBG_RX_PIN         PIN(PORT_A, 10u)
#define DBG_RX_AF          1u
#define DBG_BAUD           115200u

/* ---- TM1640B (controlador de LEDs) -----------------------------------------
 *  MESURAT amb continuitat (28-12-2026):
 *      TM1640B pota 7 (DIN)  -> HC32 pota 41 = PB05
 *      TM1640B pota 8 (SCLK) -> HC32 pota 40 = PB04
 *  Amb DISPLAY=0 nomes son etiquetes: PB04 i PB05 queden com a entrades. */
#define TM1640_DIN_PIN     PIN(PORT_B, 5u)
#define TM1640_SCLK_PIN    PIN(PORT_B, 4u)

/* Display opcional. 0 = no s'hi inclou cap codi (per defecte). 1 = PB04 i PB05 son
 * sortides cap al TM1640B. Es compila a part amb:  python build.py --display */
#ifndef DISPLAY
#define DISPLAY 0
#endif

#endif
