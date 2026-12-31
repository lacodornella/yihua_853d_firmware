# Project background and design notes

**[M]** = measured or confirmed on the real board. **[D]** = deduced from photos, datasheets or readings, not confirmed.
Pin-by-pin details are in [PINMAP.md](PINMAP.md).

## Background
- The station is a Yihua 853D, 2 A, with a USB charging port. Its HC32L130 failed and was replaced with a blank
  HC32L130J8TA. The original firmware was never available, so nothing here is derived from it.
- First came a diagnostic firmware that keeps all outputs off, to find out what each pin does. The control firmware was
  then added in steps: fan, soldering iron, hot air, DC supply.

## How the control firmware works
- **Frames of 200 ms**, split into 10 slots of 20 ms (one mains period). The iron can use the first 6 slots; sensors are
  read near the end of the frame with the iron off. The hot air can use all 10.
- **Outputs are only driven from the SysTick interrupt** (20 kHz), and only with permission from the main loop for that
  frame. If the main loop hangs, every output goes off, and the watchdog resets the chip (about 205 ms).
- After a watchdog reset, the switches must be moved to O before anything heats again.
- The MOC3041 optotriacs switch near the mains zero crossing by themselves, so no zero-cross input is needed. None was found.
- `iron.h`, `air.h` and `psu.h` contain only logic, so they can be tested on a computer.

## Safety decisions
- Front switches cut the outputs directly in the interrupt. Position I reads 0 and O reads 1, so a broken wire counts as off.
- The hot-air relay (JK2) is in series with the triac and opens on any fault.
- Hot air never heats without fan voltage. The voltage check cannot detect a jammed fan or a wire broken after CON7, so the
  temperature-based checks (`Er4`, `Er9`) remain necessary.
- An open sensor reads about 3000 counts, not 4095, because the LM358 output does not reach its supply rail.
- When cold, the hot-air sensor reads 2 or 3, the same as a shorted sensor. The firmware cuts off if it heats and the
  reading does not rise.
- Errors stay latched until the matching switch is moved to O.

## DC supply
- The microcontroller sets the voltage: 1-bit sigma-delta at 20 kHz on pin 32, filtered and amplified by U3 [M].
- The current limit is only in the firmware. The original also cut the output for a few seconds and beeped above 2 A [M,
  according to the owner].
- Raising the limit above 2 A is not recommended: the transformer rating is unknown and its temperature is not measured.
- The unregulated input is about 28 V without load [M] and drops with load, so 20 V is probably not available at 2 A [D].

## Open points
- Test on the mains: 2 A at higher voltages, low-output warning, buzzer, iron at 350 and 400 C, standby and `SBY`.
  The supply reached 20 V, but see E4 below before using more than 15 V.
- Pin 12 (TEST VOLTAGE) reads 1.46 V with nothing connected. The path to R61/R64 and the 9.09 k to GND are good [M].
  A solder bridge between pins 11 and 12 was removed; their separation has not been rechecked.
- Pins 25 and 28 have a trace but an unknown function. Pins 4, 5, 6 and 46 look unused. Do not drive any of them.
- Fan voltage scale (x11) is calculated, not compared with a multimeter.
- Whether the board GND is isolated from the mains.
- Whether E4 (100 uF, 16 V) is directly across the DC output. If it is, 20 V exceeds its rating. Also the voltage rating of the
  input capacitor.
- Idea: a constant-current mode for the DC supply, using the AUTO/MAN button, which currently does nothing.
