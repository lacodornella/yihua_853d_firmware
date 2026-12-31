# Yihua 853D replacement firmware (HC32L130J8TA)

Open replacement firmware for a **Yihua 853D (2A, USB)** soldering / hot-air rework station with a built-in
bench supply. The original HC32L130 microcontroller died and its firmware was not available, so the board was
reverse engineered and a new firmware was written for a blank HC32L130J8TA.

![Front panel during the display test](docs/images/front-panel.jpg)

It controls the soldering iron, the 230 V hot-air gun, and the adjustable DC supply.

> [!WARNING]
> **This firmware switches 230 V mains and heaters. A mistake can cause electric shock, burns or fire.**
> It was written for, and tested on, **one single board** (marked `853D USB-HD-V1`). Other revisions may be wired
> differently: check every pin against [PINMAP.md](PINMAP.md) before using it. It has no certification and comes
> with no warranty. Never leave the station unattended.

## Status

| Function | Tested on the real station | Not tested yet |
|---|---|---|
| Fan | speed control, supply voltage reading (0 / 9.4 / 29.1 V) | |
| Soldering iron | up to 300 C, checked with a probe at 250 C | 350 and 400 C, standby, `SBY` |
| Hot air | heating and regulation; calibrated at 90, 177 and 225 C; heater cut-off and fan stop in the cradle | above 225 C (extrapolated) |
| DC supply | reaches 20 V; current reading; cut-off between 2.0 and 2.2 A at about 5.7 V, with automatic retry | 2 A at higher voltages, low-output warning, buzzer |
| TEST VOLTAGE input | reads a false value (about 30 V) with nothing connected: **do not use it** | |

Everything was also run in a CPU emulator with fault scenarios (stuck program, dead ADC, open sensor, shorted triac,
dead fan, short circuit on the output). The emulator scripts are not part of this repository.

## Safety rules

- **Never connect the computer's USB while the station is plugged into the mains.** It is not known whether the board
  GND is isolated from 230 V.
- The area around U13, JK2 and CON13/14/15 carries 230 V whenever the station is plugged in, even with the heater off.
- The transformer's 230 V input and its 30 V output are **both red-red pairs**. Mark the wires before removing them.
- Do not remove the cut-offs in `src/iron.h`, `src/air.h` and `src/psu.h`.
- While the microcontroller is blank or being flashed, nothing drives pin 32 and the DC output can rise to **28 V**.
  Do not connect a load.
- Do not enable *Encrypt* or read protection on the chip.

## Using the station

Heaters are always tied to the front switches: **REWORK at O turns off the hot air, SOLDER at O turns off the iron**.
A switch that is already at I when the station powers up does nothing (`Er0`) until it is moved to O.

### Soldering iron
- SOLDER at I heats to the set point. K3/K4 set 50 to 400 C (300 C at power-up).
- After 5 minutes without moving the handle it drops to 200 C (dot on the last digit). After 10 minutes it stops and
  shows `SBY`; move SOLDER to O to clear it.

### Hot air
- REWORK at I heats to the set point. K1/K2 set 100 to 450 C (200 C at power-up). AIR sets the fan from 40 to 100 %.
- Start sequence: 3 s of fan, 3 s with the relay closed and the triac off (checks for a shorted triac), then heating.
- Below 100 C the display shows `OFF`: fan only, heater locked out.
- **Gun in the cradle:** heater and relay off at once, the fan cools the gun and then stops. Picking it up starts again.
- REWORK at O: heater off, and the fan keeps running until the gun is cool (30 s to 3 min).
- After 30 minutes out of the cradle without touching K1, K2 or AIR it stops and shows `SBY`.
- SMD REWORK dots: first digit = gun in cradle, last digit = relay closed.

### DC supply
- DC POWER at I ramps up 1 V every 200 ms to the VOLTAGE setting, **0 to 20 V** (the original range was 0 to 15 V).
- V shows the measured voltage and A the current in amperes.
- **Overcurrent:** above 2.05 A for 50 ms, or 3 A for 3 ms, the output is cut, V shows `0L` and the buzzer beeps for
  3 s. Then it ramps up again from 0.
- **V blinking:** the output has been below the set voltage for 1 s. The transformer cannot deliver that much current at
  that voltage. This is only a warning.
- **Do not go above 15 V until capacitor E4 has been checked.** E4, beside the output terminals, is marked 100 uF **16 V**. If it
  is across the output, 20 V could make it fail or burst. To restore the original range, set `PSU_MV_MAX` to 15000 and
  `PSU_DUTY_MAX` to 1720 in `src/psu.h`.
- The TEST VOLTAGE / OUTPUT DISPLAY button selects what V shows. Pressed in = external test voltage, with A blank.

### What V and A show with DC POWER at O
| Switches | V | A |
|---|---|---|
| REWORK at I | hot-air power, % | `F` and fan voltage, e.g. `F24.0` |
| Only SOLDER at I | iron power, % | raw iron sensor reading |
| All at O | blank | `F` and fan voltage |

### Error codes
Clear them by moving the matching switch to O (SOLDER, REWORK or DC POWER).

| Code | Iron | Hot air | DC supply |
|---|---|---|---|
| `---` | sensor disconnected | sensor open | |
| `Er0` | switch was at I at power-up | same | same |
| `Er1` | sensor was disconnected | sensor was open | |
| `Er2` | sensor shorted | fan below 5 V for 1 s | |
| `Er3` | reading over 2480 (about 433 C) | reading 1760 or more (about 511 C) | 1.5 V too high for 5 s |
| `Er4` | heating but the reading does not move | same | |
| `Er5` | impossible jump in the reading | same | |
| `Er7` | microcontroller supply out of range | same | same |
| `Er8` | | heats with the triac off: shorted triac | |
| `Er9` | | too hot for the power used: no airflow | |
| `Err` | on both displays: watchdog reset or ADC failure. Move REWORK and SOLDER to O | | |

**Known limitation:** if a sensor froze just below the set point, `Er4` could take 1 to 3.5 minutes on the iron and up
to about 9 minutes on the hot air. In the thermal model the air heater reached about 660 C in that worst case.

## Building

You need Python 3 and `arm-none-eabi-gcc`, either in `PATH` or anywhere under `tools/`. The version used here is
PlatformIO's `toolchain-gccarmnoneeabi` 1.120301.0.

| Command | Output | Purpose |
|---|---|---|
| `python build.py --control` | `build/yihua853d_control.hex` | the full station firmware |
| `python build.py` | `build/yihua853d_diag.hex` | pin diagnostics, all outputs off |
| `python build.py --display` | `build/yihua853d_diag_DISPLAY.hex` | diagnostics plus display test |

## Flashing

The flashing and monitor scripts are for **Windows** and use a USB-serial adapter (tested with a CH340) on header J2,
powered at 5 V.

1. **Get the loader.** The script needs the vendor's RAM loader `m_flash.hc006`, which is not included because it is
   proprietary. Copy `hdsc/XHSC.m_flash.hc006` from [kicer/hc32flash](https://github.com/kicer/hc32flash) to
   `tools/xhsc-isp/m_flash.hc006`. The script checks its SHA-256 before using it.
2. **Unplug the station from the mains** and disconnect any load.
3. Connect J2: VCC, GND, TXD and RXD, plus BOOT to VCC. BOOT must be high **before** power is applied, so plug in the
   USB last.
4. Check that the chip answers. This writes nothing:
   `python -B tools/flash_hc32l13x.py COM4 --check`
5. Write and verify:
   `python -B tools/flash_hc32l13x.py COM4 --write build/yihua853d_control.hex`
   If the chip is not blank, its contents are first saved to `flash_anterior_*.bin`.
6. Disconnect BOOT, the USB and all J2 wires before plugging the station into the mains.

The script has no protection or encryption commands and stops if the chip is read-protected. It tolerates error 31,
which some CH340 drivers return when the port is configured. The vendor tool, XHSC ISP, was not tested by us.

## Serial port (115200 8N1)

Use it only with the station unplugged, powered from USB.

- **Control firmware:** press Enter three times to get one status line per second.
- **Diagnostic firmware:** press Enter three times to activate the output, then use these keys:

| Key | Action |
|---|---|
| `h` | help |
| `e` | state of every pin |
| `a` / `m` | read the ADC once / every second |
| `c` | stop or resume change notifications (on by default) |
| `d` | next display test pattern (`--display` build only) |
| `p` | pull-up / pull-down test. **Do not use it:** a pull-up could switch on something unknown |

`monitor.cmd` opens a live monitor and saves a copy in `registres/`. `tools/registre.py COM4 180` records for 3 minutes.
`tools/loopback_ch340.py` tests the adapter alone, with TXD and RXD joined.

## Repository layout

| Path | Contents |
|---|---|
| `src/control.c` | station firmware: outputs, ADC, displays, main loop |
| `src/iron.h`, `src/air.h`, `src/psu.h` | regulation and protections, with no register access |
| `src/main.c` | diagnostic firmware |
| `src/board_config.h` | pin assignments |
| `PINMAP.md` | pin map, circuit notes, measurements, calibration and board photos |
| `CONTEXT.md` | project background, design decisions and open points |
| `registres/` | serial logs of the measurements |
| `vendor/` | third-party headers, see [vendor/ORIGEN.md](vendor/ORIGEN.md) |

Source comments, script messages and serial output are in Catalan.

## Licensing

The project's own code has no licence yet, so no reuse rights are granted for now. Files in `vendor/` keep their own
licences. This project is not affiliated with Yihua, HDSC or XHSC.
