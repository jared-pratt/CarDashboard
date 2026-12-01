#pragma once
// ── Generic manual car: a starting point for any car with a manual gearbox ──
// Copy this file (e.g. cars/my_car.h), fill in what you know, and point CAR_PROFILE
// in config.h at it. Unknown values can stay as they are; the notes say what each affects.
#define CAR_NAME              "My car"
#define TRANSMISSION_MANUAL   1        // gear display + shift screen + "shift up" hint

// OBD speed is usually within a few % of true speed. Compare with GPS at a steady speed:
// new = old × (GPS speed / displayed speed). Affects speed, distance and mpg.
#define SPEED_CORRECTION      1.0f
// Tire rolling circumference in meters (gear detection only). From the size on the sidewall,
// e.g. 205/55R16: (16 × 25.4 + 2 × 0.55 × 205) × π / 1000 = 1.985
#define WHEEL_CIRC_M          1.95f

// Overall ratio of each gear (gearbox ratio × final drive), from the owner's manual or a spec
// sheet. Gear detection learns the real values within ±10% while you cruise, so close is enough.
// These are typical for a 5-speed compact car.
static const float GEAR_RATIOS[] = { 13.4f, 7.6f, 5.2f, 3.9f, 3.2f };
#define NUM_GEARS             5        // 1-6 (the H-pattern screens draw 5 gears)

#define ENGINE_DISPLACEMENT_L 2.0f     // airflow "breathing %" on the Airflow screen
#define REDLINE_RPM           6500     // red zone on the RPM gauge
#define SHIFT_LIGHT_RPM       6000     // all screens flash above this; 0 = off
#define ECO_UPSHIFT_RPM       2800     // "shift up" hint; 0 = off

#define TANK_GAL              13.0f    // range estimate (used when the car doesn't report fuel level)
#define LOW_FUEL_GAL          1.8f

// Set to the car's odometer reading the first time you flash (re-flash with a new value to re-sync)
#define STARTING_ODOMETER     0.0
// Fine-tune after a long drive: new = old × (car's trip meter / CarCoach miles). Many cars report
// whole km/h with the fraction dropped, which reads ~1% low (1.01).
#define ODO_CORRECTION        1.0
