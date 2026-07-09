# Pico Compass Test

Reads heading from an Adafruit LIS2MDL triple-axis magnetometer (STEMMA QT)
on a Raspberry Pi Pico and streams it over serial.

## Hardware

- Raspberry Pi Pico
- [Adafruit Terminal PiCowbell for Pico](https://www.adafruit.com/product/5907) (optional, but this is what the wiring below assumes)
- Adafruit LIS2MDL Triple-axis Magnetometer (STEMMA QT / Qwiic)
- STEMMA QT / JST-SH cable

## Wiring

If using the PiCowbell: plug the Pico into the PiCowbell's sockets, then
connect the LIS2MDL to the PiCowbell's STEMMA QT port with a JST-SH cable.
No pin remapping needed — the PiCowbell's STEMMA QT port is wired to the
Pico's default I2C0 pins, same ones used in `src/main.cpp`.

If wiring directly to a bare Pico instead:

| LIS2MDL (STEMMA QT) | Pico          |
|----------------------|---------------|
| VIN                  | 3V3 (pin 36)  |
| GND                  | GND (pin 38)  |
| SDA                  | GPIO4 (pin 6) |
| SCL                  | GPIO5 (pin 7) |

## Prerequisites

- [PlatformIO Core](https://platformio.org/install/cli): `pip install platformio`
- USB cable to the Pico

First build will download the toolchain, the `earlephilhower` Arduino core
for RP2040, and the Adafruit libraries automatically — this can take a
few minutes.

## Build

```bash
pio run
```

## Upload

Hold the **BOOTSEL** button while plugging the Pico into USB (or press the
PiCowbell's reset button while holding BOOTSEL if already plugged in), then:

```bash
pio run -t upload
```

The Pico should reboot and start running automatically after upload.

## Run / view output

```bash
pio device monitor
```

(115200 baud, already configured in `platformio.ini`.)

You don't have to use `pio device monitor` — the Pico shows up as a
standard USB-CDC serial port, so any terminal program works as long as
it's set to **115200 baud, 8N1**. Find the port first:

```bash
pio device list
# or
ls /dev/ttyACM*
```

Then use whichever tool you prefer:

```bash
picocom -b 115200 /dev/ttyACM0   # exit with Ctrl-A Ctrl-X
screen /dev/ttyACM0 115200       # exit with Ctrl-A K
```

Or PuTTY (works on Linux too): set Connection type to "Serial", Serial
line to `/dev/ttyACM0`, Speed to `115200`, then Open.

Note: the port number can change (e.g. `ttyACM0` -> `ttyACM1`) after an
unplug/replug or re-flash, so re-check `pio device list` if your
terminal can't connect.

## Usage

With the sensor connected and the code running, the serial monitor prints
one line every 200ms:

```
X: 12.3 Y: -45.6 Z: 30.1 uT  Heading: 285.4 deg (NW)
```

To verify the sensor works as a compass:

1. Lay the board flat on a table, away from motors, speakers, or other
   magnets.
2. Rotate it slowly in a full circle.
3. Confirm the heading sweeps smoothly through 0-360 degrees with no
   jumps or dead zones, and that the cardinal direction roughly matches
   a phone compass held alongside it.

No tilt compensation is applied — keep the board level for accurate
readings, since this is meant as a functional bench check, not a
production-grade compass.

## Troubleshooting

- **"Could not find LIS2MDL, check wiring!"** — check the STEMMA QT cable
  is fully seated on both ends, and that you're on the STEMMA QT port
  (not one of the spare breakout holes).
- **No serial output at all** — confirm you're on the right serial port
  (`pio device monitor` auto-detects it; use `pio device list` to check),
  and that the upload actually completed.
- **Heading jumps or is noisy** — move away from nearby ferrous metal,
  motors, or magnets; the LIS2MDL is sensitive to nearby fields.
