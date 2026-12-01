#pragma once
#include <stdint.h>

// ── Shared SPI bus ───────────────────────────────────────────────────
#define TFT_SCK     18
#define TFT_MOSI    23
#define TFT_DC       2
#define TFT_RST      4

// ── Chip-select per display ──────────────────────────────────────────
#define TFT1_CS     15
#define TFT2_CS     13
#define TFT3_CS     25

// ── Backlight ────────────────────────────────────────────────────────
// If the displays' BLK/BL pins are wired (together) to a GPIO, put it here
// for real hardware dimming. Leave -1 to dim in software (scales colours;
// blacks stay at the panel's native black level).
#define TFT_BL      -1

// ── Buttons ──────────────────────────────────────────────────────────
//  BTN1 tap: next left screen      hold: brightness
//  BTN2 tap: next centre screen    hold: display style
//  BTN3 tap: next right screen     hold 3s: reset / action for that screen
#define BTN1_PIN    33
#define BTN2_PIN    32
#define BTN3_PIN    27
#define HOLD_MS          1000   // BTN1/BTN2 hold
#define ACTION_HOLD_MS   3000   // BTN3 hold (resets)

// ── Set DEMO_MODE 1 to run without a car ────────────────────────────
#ifndef DEMO_MODE
#define DEMO_MODE   0
#endif

// ── Set PID_TEST 1 to probe which PIDs your car supports at boot ─────
// Results printed to Serial. Set back to 0 after testing.
#define PID_TEST    0
// Print every ELM327 command/response to Serial (slows polling a little)
#define OBD_DEBUG   0
// OBD adapter: leave "" to find any BLE ELM327 adapter (the one used last time is preferred).
// Set its Bluetooth name (e.g. "OBDBLE", "IOS-Vlink") to only ever connect to that one.
#define OBD_ADAPTER_NAME   ""
// Auto-detected polling speed-ups (response-count suffix, multi-PID requests).
// Set 0 if your adapter misbehaves with them.
#define OBD_FAST_MODES 1
// ELM327 reply timeout (ATST, hex, ×4 ms). Default 32 = 200 ms is waited out after every reply on
// adapters that ignore the "1 reply" hint. 19 = 100 ms; your ECU answers within 50 ms.
#define ELM_TIMEOUT "19"
#define BENCH_AT_BOOT 0   // 1 = print per-operation cycle counts at boot (diagnostics)

// ── Your car ─────────────────────────────────────────────────────────
// Everything specific to one car (gearing, tires, engine, tank, odometer) lives
// in a profile under src/cars/. Pick one here, or per build environment in
// platformio.ini with  -DCAR_PROFILE='"cars/generic_manual.h"'.
// New car: copy cars/generic_manual.h (or generic_automatic.h) and fill it in.
#ifndef CAR_PROFILE
#define CAR_PROFILE "cars/corolla_2006_ce_mt.h"
#endif
#include CAR_PROFILE
#ifndef TRANSMISSION_MANUAL
#error "car profile must define TRANSMISSION_MANUAL (1 = manual, 0 = automatic)"
#endif
static_assert(NUM_GEARS>=1&&NUM_GEARS<=6,"NUM_GEARS must be 1-6");

// Rough crank horsepower per g/s of airflow (gasoline, ~0.5 lb/hp·hr BSFC)
#define HP_PER_GS              1.30f

// ── Odometer ─────────────────────────────────────────────────────────
// STARTING_ODOMETER and ODO_CORRECTION are in the car profile.
// Gaps between speed samples longer than this (BLE dropout) aren't counted
#define ODO_MAX_GAP_MS     5000

// ── Fuel ─────────────────────────────────────────────────────────────
// Cars that report fuel level over OBD use it; otherwise range is estimated from
// fuel burned since you last held BTN3 on the Range/Fuel screen at a fill-up.
// TANK_GAL and LOW_FUEL_GAL are in the car profile.
#define FUEL_PRICE          3.25f  // $/gal for trip cost; 0 hides cost

// ── Driving coach ────────────────────────────────────────────────────
// SHIFT_LIGHT_RPM and ECO_UPSHIFT_RPM are in the car profile (they depend on the engine)
#define WARN_TEMP_C        105.0f
#define HARD_ACCEL_G       0.28f
#define HARD_BRAKE_G       0.35f

// ── Units ────────────────────────────────────────────────────────────
// Readings are kept in km/h, miles, gallons and °C inside; these only change what's shown.
#ifndef UNITS_METRIC
#define UNITS_METRIC       0      // 1 = km/h, km, litres, L/100 km   0 = mph, miles, gallons, mpg
#endif
#ifndef TEMP_FAHRENHEIT
#define TEMP_FAHRENHEIT    0      // 1 = °F   0 = °C
#endif

// ── Display ──────────────────────────────────────────────────────────
// SPI clock for the three GC9A01s. Sending one full screen takes ~23 ms at
// 40 MHz, ~12 ms at 80 MHz. Try 80000000; if you see speckles, stripes or
// wrong colours (long wires, shared bus), go back to 40000000.
#define TFT_SPI_HZ         40000000
// Rows drawn per pass (must divide 240). Smaller = less RAM, more passes.
#define RENDER_BAND_ROWS   80
#define PANEL_BGR          0      // 1 if red and blue look swapped
#define COLOR_TEST         0      // 1 = colour test bars on boot
// After the engine turns off: show a trip summary, then dim to a parked screen
#define TRIP_SUMMARY_MS    45000

// ── Screens ──────────────────────────────────────────────────────────
// Each display cycles through its own list (tap its button). Reorder,
// remove or move screens between displays freely. Screens that need a
// reading your car doesn't support are skipped automatically.
enum ScreenId : uint8_t {
  S_RPM, S_MPG, S_LOAD, S_TIMING, S_POWER, S_AIRFLOW, S_SENSORS,     // engine
  S_SPEED, S_THROTTLE, S_SHIFT, S_ODO, S_TRIP, S_ACCEL, S_LAUNCH, S_ECO, // driving
  S_COOLANT, S_AVGMPG, S_FUELTRIM, S_FUELUSED, S_RANGE, S_HEALTH,    // fuel & health
  S_COUNT
};
static const ScreenId LEFT_SCREENS[]   = { S_RPM, S_MPG, S_LOAD, S_TIMING, S_POWER, S_AIRFLOW, S_SENSORS };
static const ScreenId CENTER_SCREENS[] = { S_SPEED, S_THROTTLE, S_SHIFT, S_ODO, S_TRIP, S_ACCEL, S_LAUNCH, S_ECO };
static const ScreenId RIGHT_SCREENS[]  = { S_COOLANT, S_AVGMPG, S_FUELTRIM, S_FUELUSED, S_RANGE, S_HEALTH };
