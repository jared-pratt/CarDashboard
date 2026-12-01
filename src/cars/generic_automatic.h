#pragma once
// ── Generic automatic car ────────────────────────────────────────────
// Like generic_manual.h, but with no gear display: a torque converter slips, so rpm ÷ speed
// doesn't identify the gear reliably. The Shift screen is skipped and the RPM/speed screens
// don't show a gear.
#define CAR_NAME              "My car"
#define TRANSMISSION_MANUAL   0

#define SPEED_CORRECTION      1.0f     // new = old × (GPS speed / displayed speed)
#define WHEEL_CIRC_M          1.95f    // unused without gear detection
static const float GEAR_RATIOS[] = { 1.0f };   // unused
#define NUM_GEARS             1

#define ENGINE_DISPLACEMENT_L 2.0f
#define REDLINE_RPM           6500
#define SHIFT_LIGHT_RPM       0        // off: the gearbox shifts by itself
#define ECO_UPSHIFT_RPM       0

#define TANK_GAL              13.0f
#define LOW_FUEL_GAL          1.8f

#define STARTING_ODOMETER     0.0
#define ODO_CORRECTION        1.0
