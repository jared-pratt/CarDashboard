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
// Auto-detected polling speed-ups (response-count suffix, multi-PID requests).
// Set 0 if your adapter misbehaves with them.
#define OBD_FAST_MODES 1
// ELM327 reply timeout (ATST, hex, ×4 ms). Default 32 = 200 ms is waited out after every reply on
// adapters that ignore the "1 reply" hint. 19 = 100 ms; your ECU answers within 50 ms.
#define ELM_TIMEOUT "19"
#define BENCH_AT_BOOT 0   // 1 = print per-operation cycle counts at boot (diagnostics)

// ── 2006 Toyota Corolla CE — C59 5-speed MT ──────────────────────────────────
// Speed correction: OBD speed under-reads with larger tires.
// Formula to adjust: new = old * (GPS_speed / displayed_speed)
#define SPEED_CORRECTION  1.016f

// Wheel circumference for 215/45/R17 (meters) — used in RPM-based gear detection
#define WHEEL_CIRC_M  1.9639f

// Overall gear ratios for the Corolla's C59 5-speed: 3.166 / 1.904 / 1.310 / 0.969 / 0.815 × final
// drive 3.941 (≈ 3000 rpm at 70 mph in 5th). The old table (C60 numbers × 4.312) put real 4th in
// 5th's window and real 5th outside every window, so 4th never showed and 5th read as neutral.
// Changing this table discards the ratios the firmware learned and saved for the old one.
static const float GEAR_RATIOS[] = { 12.48f, 7.50f, 5.16f, 3.82f, 3.21f };
#define NUM_GEARS  5

#define ENGINE_DISPLACEMENT_L  1.794f   // 1ZZ-FE
#define REDLINE_RPM            6400
// Rough crank horsepower per g/s of airflow (gasoline, ~0.5 lb/hp·hr BSFC)
#define HP_PER_GS              1.30f

// ── Odometer ─────────────────────────────────────────────────────────
// To re-sync with the dash: set this to what the car's odometer reads and
// re-flash. A changed value is detected at boot and replaces the stored total.
#define STARTING_ODOMETER  342812.6
// Multiplier on the OBD speed when counting miles. The car reports whole km/h (fraction dropped),
// so 1.0 read ~1% low: 15.2 mi counted vs 15.4 on the dash (Nov 2026). Re-check over a long trip:
// new = old × (car's trip meter miles / CarCoach miles over the same drive).
// 1.010 then read slightly ahead of the dash (Dec 2026): halved to 1.005.
#define ODO_CORRECTION     1.005
// Gaps between speed samples longer than this (BLE dropout) aren't counted
#define ODO_MAX_GAP_MS     5000

// ── Fuel ─────────────────────────────────────────────────────────────
// The 2006 Corolla doesn't report fuel level over OBD, so range is estimated
// from fuel burned since you last held BTN3 on the Range/Fuel screen at a fill-up.
#define TANK_GAL           13.2f
#define LOW_FUEL_GAL        1.8f   // warn below this (estimated)
#define FUEL_PRICE          3.25f  // $/gal for trip cost; 0 hides cost

// ── Driving coach ────────────────────────────────────────────────────
#define SHIFT_LIGHT_RPM    6000   // all screens flash above this; 0 = off
#define ECO_UPSHIFT_RPM    2800   // "shift up" hint on the RPM screen; 0 = off
#define WARN_TEMP_C        105.0f
#define HARD_ACCEL_G       0.28f
#define HARD_BRAKE_G       0.35f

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
