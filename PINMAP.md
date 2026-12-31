# Pin map and circuit notes: Yihua 853D, HC32L130J8TA (LQFP-48)

Board marking: `853D USB-HD-V1`. Dates are from December 2026.

- **Measured**: checked with a multimeter, or confirmed by operation, on this board.
- **Photo**: read from photos of the board, not measured.
- **Deduced**: inferred from the circuit or datasheets, not confirmed.
- **Datasheet**: expected from the datasheet, not checked on the board.

## Danger
- **Pins 19, 21 and 22 switch heaters.** Pins 21 and 22 control 230 V.
- The area around U13, JK2 and CON13/14/15 carries 230 V whenever the station is plugged in, even with the heater off.
- The transformer's 230 V input and 30 V output are both red-red pairs. Never swap them.

## Pins

| Pin | Port | Connected to | Status |
|---|---|---|---|
| 1 | VCAP | capacitor only, do not power | Datasheet |
| 2 | PC13 | DC POWER switch (CON20). I = 0, O = 1 | Measured |
| 3 | PC14 | TEST VOLTAGE / OUTPUT DISPLAY button (CON19), 1k in series. Pressed = 0 | Measured |
| 4 | PC15 | no visible trace, probably unused | Photo |
| 5, 6 | PD00, PD01 | no visible trace or crystal, probably unused | Photo |
| 7 | RESETB | J1 RST | Datasheet |
| 8, 23, 47 | AVSS, DVSS | GND | Datasheet |
| 9, 24, 48 | AVCC, DVCC | supply | Datasheet |
| 10 | PA00 (AIN0) | wiper of the VOLTAGE potentiometer; also R78, not fitted. Analog input only | Measured |
| 11 | PA01 (AIN1) | R47. Probably the level of a mobile phone RF detector (deduced). Analog input only | Measured to R47 |
| 12 | PA02 (AIN2) | TEST VOLTAGE terminal through R61/R64, divider x21. Analog input only | Measured |
| 13 | PA03 (AIN3) | DC supply output through R66/R67, divider x9.33. Analog input only | Measured |
| 14 | PA04 (AIN4) | DC supply current: 0.1 ohm shunt amplified by U19. Analog input only | Measured |
| 15 | PA05 (AIN5) | fan voltage, divider x11. Analog input only | Measured |
| 16 | PA06 (AIN6) | iron temperature: U2 pin 7 -> R6 | Measured |
| 17 | PA07 (AIN7) | hot-air temperature: thermocouple -> U2 -> R55 | Measured |
| 18 | PB00 (AIN8) | AIR potentiometer. **Reversed:** maximum = 3, minimum = 4067 | Measured |
| **19** | **PB01** | **Iron heater:** transistor -> MOC3041 -> BT137. 1 = on | Measured |
| 20 | PB02 (AIN16) | tilt sensor in the iron handle, through R10 (1k) and CON2 | Measured |
| **21** | **PB10** | **Hot-air triac, 230 V:** transistor -> U14 (MOC3041) -> U13 (BTA12). 1 = on | Measured to U14 |
| **22** | **PB11** | **Hot-air relay, 230 V:** R56 -> Q10 -> JK2 (12 V). 1 = closed | Measured to R56 |
| 25 | PB12 | towards the U20 group, probably fan current (deduced). Do not drive | Photo |
| 26 | PB13 | buzzer U18: R81 (4.7k) -> Q12 -> R74 (10 ohm). 1 = current flows | Measured to Q12, rest from photos |
| 27 | PB14 | button K4, iron temperature down. Pressed = 0 | Measured |
| 28 | PB15 | R40 (1k), then unknown. Do not drive | Photo |
| 29 | PA08 | fan: R30 -> Q6 -> U7. **Inverted:** 0 = running, 1 = stopped | Measured |
| 30 | PA09 (UART0_TXD) | J2 TXD | Measured |
| 31 | PA10 (UART0_RXD) | J2 RXD | Measured |
| 32 | PA11 | DC supply set point: R4 (200k) -> R7 (10k) -> U3 pin 3. **Never leave it at a constant 1** | Measured |
| 33 | PA12 | button K3, iron temperature up. Pressed = 0 | Measured |
| 34, 37 | PA13, PA14 | J1 SWDIO, SWCLK | Datasheet |
| 35 | PD06 | hot-air gun cradle sensor. 0 = gun in cradle | Measured |
| 36 | PD07 | AUTO/MAN button (CON16), 1k in series. Pressed = 0 | Measured |
| 38 | PA15 | SOLDER switch (probably CON18), 1k in series. I = 0, O = 1 | Measured |
| 39 | PB03 | REWORK switch (CON17), 1k in series. I = 0, O = 1 | Measured |
| 40 | PB04 | TM1640B pin 8 (SCLK) | Measured |
| 41 | PB05 | TM1640B pin 7 (DIN) | Measured |
| 42 | PB06 | button K1, air temperature up. Pressed = 0 | Measured |
| 43 | PB07 | button K2, air temperature down. Pressed = 0 | Measured |
| 44 | PD03 (BOOT0) | J2 BOOT, 10k pull-down on the board. High at reset = programming mode | Measured |
| 45 | PB08 | not connected | Measured |
| 46 | PB09 | no visible trace, probably unused | Photo |

All switches, buttons and contact sensors need the internal pull-up. J2 VCC also goes to TM1640B pin 17. The board runs at
5 V: about 5.05 V when powered from USB, calculated from the chip's internal 1.2 V reference (973 counts).

If a button or display does not respond, check the solder joints of the HC32 first. That was the cause on this board.

## Photos

**Component side.** The HC32 is U8, below J1 and J2. The DC supply is on the left, the iron triac at the bottom centre, and
the 230 V area (JK2, U13, CON13/14/15) at the bottom right.

![Component side of the board](docs/images/pcb-components.jpg)

**Front side**, with displays, buttons, potentiometers, the iron connector (CON2) and the USB port.

![Front side of the board](docs/images/pcb-front.jpg)

**Microcontroller area.** J2 is the slanted header used for flashing.

![Microcontroller, J1, J2 and buzzer](docs/images/mcu-area.jpg)

**Wiring with the board installed.**

![Board installed in the chassis](docs/images/wiring.jpg)

The transformer and gun photos are in their own sections below.

## Displays: TM1640B
Segments: SEG1 = e, SEG2 = d, SEG3 = dot, SEG4 = c, SEG5 = g, SEG6 = f, SEG7 = a, SEG8 = b.

| Display | GRID, left to right |
|---|---|
| SMD REWORK (3 digits) | 3, 2, 1 |
| SOLDER STATION (3) | 5, 6, 7 |
| V (3) | 10, 9, 8 |
| A (4) | 12, 13, 14, 15 |

TM1640B address = GRID - 1. GRID 4 and 11 light no visible digit. Confirmed on the real panel.

## Output transistors
Q4 (pin 19), Q11 (21), Q10 (22) and Q6 (29) are marked 1AM (MMBT3904, NPN) and have one leg on GND (measured). There is no
pull-down on the board: about 740k from pin 19 to GND and 790k from pin 21, the same as the unconnected pin 45.

## Soldering iron
- Handle, measured cold: heater 3.4 ohm, sensor 49.3 ohm. The sensor is resistive (PTC), not a thermocouple.
- Supply about 26 V AC, from the transformer label (not measured). Cold, that would be about 200 W, so the firmware limits
  power while cold.

**Calibration in use: C = 0.2456 x reading - 176.1**

| Reading (pin 16) | Tip | Power | Note |
|---|---|---|---|
| 778 | about 15 C | 0 | cold, on mains |
| 1462 | 183 C | | Sn60Pb40 solder solidifying on the tip |
| 1735 | 250 C | 14-15 % | probe in a drop of solder, agrees with the display |
| 1926 | 297 C | 21 % | display at 300 C |
| 3016 | | | sensor disconnected |

Dry probe readings below 183 C came out low and were not used.

## Hot air, 230 V
- Live goes through triac U13 and then relay JK2, in series (measured). It only heats when both conduct.
- Heater 76.5 ohm, about 690 W at 230 V. No leakage to the tube, and the tube is earthed (measured).
- Thermocouple -> R54 (470 ohm) -> U2 pin 3. R53 (4.7M) from U2 pin 8 pulls the input up, so an open sensor reads
  about 2960. Gain about 91.9 from R58 (30k) and R57 (330 ohm) (deduced). Assumed type K.

**Calibration in use: C = 22 + reading / 3.6**

| Reading (pin 17) | Air at the nozzle | Power |
|---|---|---|
| 2 to 3 | cold | 0 |
| 235 | 90 C | 10 % |
| 560 | 175-180 C | 16 % |
| 730 | 220-230 C | 21 % |

About 9.7 C per 1 % of power. The AIR position during the last two points was not recorded and is assumed to be maximum.
Above 225 C the values are extrapolated.

### Gun connectors (gun board 858-3V3)
HANDLE = blue, GND = green, SENSOR = red, FAN- = white, FAN+ = brown, HOT x2. CON12 takes red, green and blue; CON7 takes
white and brown.

![Inside the hot-air handle](docs/images/hot-air-handle.jpg)

### Fan voltage: pin 15
CON7 brown (FAN+) -> R95 (100k) -> node -> R101 (10k) -> GND; node -> R102 (1k) -> pin 15 (measured). The scale is
x11, about 13.6 mV per count (calculated).

| Condition | Displayed |
|---|---|
| fan stopped | 0.0 V |
| AIR at minimum | 9.4 V |
| AIR at maximum | 29.1 V |

`Er2` trips below 5 V. It does not detect a jammed fan or a wire broken after CON7.

## DC supply
### How it works
```
pin 32 --R4 200k--R7 10k--+-- U3 pin 3 (+)      U3 pin 1 -- R17 -- Q2 -- R14 -- Q1 -- 47 ohm -- 2N3773 base
                          C2                    U3 pin 2 (-) -- R12 15k -- GND
                          |                                  \- R19 100k -- output +
                         GND
```
- U3 regulates the voltage: **output = 7.67 x voltage at U3 pin 3** (1 + 100k/15k). The micro sets the average level of
  pin 32. If that pin floats, the output rises to about 28 V.
- Pass transistor: 2N3773 on the rear chassis, on CON3. White = base; black and blue = collector and emitter, order unknown.
  With CON3 unplugged the output stays at 0 V.
- Q1 = 2SB647 (PNP), Q2 = MMBT3904 (NPN), with its third leg on zener DZ6.
- VOLTAGE potentiometer: pin 1 GND, wiper to pin 10 of the micro, pin 3 VCC.
- The current shunt is R29, 0.1 ohm 1 % (blue resistor), amplified by U19 (OP07C).
- Relay JK1 (24 V) seems to select the 10 V or 20 V transformer tap from the output voltage, without the micro (deduced).

- **Capacitor E4, beside the output terminals, is marked 100 uF 16 V** (photo). It is not known whether it sits directly across
  the output. Until that is checked, **do not set more than 15 V**.

### Voltage and current calibration
With a load that measures 82.8 ohm:

| Multimeter | V display (before correction) | Current (calculated) | Reading (pin 14) |
|---|---|---|---|
| 10.03 V, no load | 10.1 | 0 | 2 |
| 5.2 V | 5.23 | 63 mA | 69 |
| 10.12 V | 10.2 | 122 mA | 135 |
| 14.5 V | 14.6 | 175 mA | 195 |

- **mA = (reading + 1.5) x 0.891** at a reference reading of 973. 2 A is about 2240 counts.
- The voltage reading was then corrected by -0.7 %.

### Cut-off test
| Multimeter | A display |
|---|---|
| 1.7 V | 0.609 |
| 3.5 V | 1.252 |
| 5.16 V | 1.835 |
| about 5.7 V | cuts off |

The load measured 3.4 ohm including 0.6 to 0.8 ohm of test leads, so it was really 2.6 to 2.8 ohm. The displayed current gives
2.8 ohm at every point, and the cut-off falls **between 2.0 and 2.2 A**.

### TEST VOLTAGE: pin 12
- R61 (200k) from the terminal and R64 (10k) to GND, full scale about 106 V (calculated). The front panel says 35 V maximum.
- The path from pin 12 to R61/R64 is good and pin 12 measures 9.09k to GND.
- **It still reads 1.46 V (about 30 V on the display) with nothing connected.** The cause is unknown. Do not use this input.
- A solder bridge between pins 11 and 12 was removed. Their separation has not been rechecked.

## Other parts
- **Transformer YH-EI76*45AA (label).** Input 220-240 V, red-red. Outputs: 26 V blue-blue; 10 V yellow-yellow, two windings;
  30 V red-red; 0-10-20 V black-white-red.

  ![Transformer label](docs/images/transformer.jpg)

- **USB port:** charging only. Its 5 V comes from a 7805 on the base chassis, on CON8. The board has another regulator,
  L7805CV (U6).
- **U20** (marked A63A, probably LM321) with R88/R90 (0.2 ohm): probably fan current (deduced).
- **RF detector:** the serpentine trace, Q8, Q9 and D16 look like a mobile phone detector feeding pin 11 (deduced). It is not
  needed for any station function.

## Sources
- HC32L13x datasheet and user manual, Rev2.1. TM1640B datasheet V1.2.
- LM321: https://edgeworker.ti.com/lit/gpn/lm321
- Fan circuit of an older 853D:
  https://www.eevblog.com/forum/repair/yihua-853d-soldering-station-details-about-fan-circuit-repair-incl-schematic/
- Raw serial logs of some of these measurements are in `registres/` (in Catalan).
