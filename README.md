# CarCoach

Three round GC9A01 displays on an ESP32, fed by a Bluetooth (BLE) ELM327 OBD-II
adapter. Built for a 2006 Toyota Corolla CE (5-speed manual), PlatformIO + LovyanGFX.

## Buttons

| | Tap | Hold 1–3 s, release | Hold 3 s |
|---|---|---|---|
| **BTN1** | next left screen | brightness (100 → 75 → 50 → 30 → 15 → 8 %) | action for the left screen |
| **BTN2** | next centre screen | next display style | action for the centre screen |
| **BTN3** | next right screen | night mode on / off | action for the right screen |

While you hold, a ring fills around that display and a chip says what releasing
(or holding on) will do. Screen actions: **Power / G-force** reset peaks ·
**Trip / Eco** reset trip · **0-60** reset best times · **Avg MPG** reset average ·
**Fuel used / Range** "I just filled up" · **Health** scan codes; hold again within
10 s to clear them.

## Display styles

Retrowave · Liquid Glass · Graphite Glass (the same glass in neutral greys, colour only for warnings) · Classic (analog) · Sketch (ink & watercolour) · HUD · Night.
The style, brightness and page on each display are remembered.

## Screens

Left: RPM (gear + upshift hint), instant MPG, load, timing, power/torque (est.), airflow
(+ volumetric efficiency), sensors (battery, air/fuel, rear O2, catalyst, elevation, engine run time).
Centre: speed, throttle, shift pattern, odometer, trip computer, G-force, 0-60 / ¼-mile timer, eco score.
Right: coolant, average MPG, fuel trim, fuel used, range, engine health (check-engine codes, readiness).

Reorder or move screens in `config.h` (`LEFT_SCREENS`, …). Screens that need a reading
your car doesn't report are skipped automatically.

Always on in the background: odometer, fuel, trip, 0-60 timing, gear learning, overheat
warning, check-engine alert, low-fuel warning, shift light (`SHIFT_LIGHT_RPM`).
After the engine turns off you get a trip summary, then the screens dim.

## Your car
Car-specific settings (gearing, tire size, engine, tank, odometer) live in a profile in `src/cars/`.
`config.h` picks one with `CAR_PROFILE` (default: `cars/corolla_2006_ce_mt.h`). For another car, copy
`cars/generic_manual.h` or `cars/generic_automatic.h`, fill it in, and point `CAR_PROFILE` at it.
Automatics get no gear display (a torque converter slips, so rpm ÷ speed doesn't identify the gear).
Host tests for another profile: `CAR=generic_manual ./tools/hosttest/run.sh`.
OBD adapter: any Bluetooth LE ELM327 adapter is found automatically (clones, Vgate vLinker/iCar, Veepeak…);
the one used last time is preferred, and `OBD_ADAPTER_NAME` in `config.h` pins it to one name. Classic-Bluetooth-only
adapters don't work (the ESP32 runs BLE only).
Units: `UNITS_METRIC` (km/h, km, litres, L/100 km) and `TEMP_FAHRENHEIT` in `config.h`.

## Setup notes

- **Odometer**: set `STARTING_ODOMETER` to what the dash reads and re-flash to re-sync.
- **Range**: the 2006 Corolla doesn't report fuel level, so range is estimated from fuel
  burned since you last held BTN3 on Fuel used / Range at a fill-up. Set `TANK_GAL`.
- **Gears** are learned from your driving (saved every 10 min), so they self-correct if
  `GEAR_RATIOS` / `WHEEL_CIRC_M` are a little off.
- **Real backlight dimming**: wire the displays' BLK pins to a GPIO and set `TFT_BL`.
  Without it brightness is done in software (blacks can't get darker).
- **Frame rate**: try `TFT_SPI_HZ 40000000`. The Serial monitor prints `[perf]` fps every 10 s.
- **Colours look swapped**: `PANEL_BGR 1`. `COLOR_TEST 1` shows test bars at boot.

## If the OBD link acts up

The firmware now recovers on its own from the "displays zero out until I unplug the
adapter" problem: it notices when the ELM327 stops answering, resets it (ATZ), and if
that fails reconnects Bluetooth. The centre display shows a chip while this happens
("searching for OBD adapter", "car not responding", "resetting adapter").
Set `OBD_DEBUG 1` to log every command/response to Serial.

## Tests

`./tools/hosttest/run.sh` runs the real firmware logic on macOS against a simulated
ELM327 + car (K-line; `CAN=1` for CAN): OBD parsing, trouble codes, adapter recovery,
a 30-minute simulated drive (odometer, fuel, 0-60, gears, poll rate), buttons, NVS
migration, uptime/millis() wraparound, and every screen × style × edge case under
AddressSanitizer. It also writes PNG contact sheets of every style to `tools/hosttest/out/`.
