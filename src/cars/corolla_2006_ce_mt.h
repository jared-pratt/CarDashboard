#pragma once
// ── 2006 Toyota Corolla CE, 1ZZ-FE, C59 5-speed manual, 215/45R17 ─────
#define CAR_NAME              "2006 Corolla CE"
#define TRANSMISSION_MANUAL   1

// Speed correction: OBD speed under-reads with larger tires.
// Formula to adjust: new = old * (GPS_speed / displayed_speed)
#define SPEED_CORRECTION      1.016f
// Wheel circumference for 215/45/R17 (meters) — used in RPM-based gear detection
#define WHEEL_CIRC_M          1.9639f

// Overall gear ratios for the Corolla's C59 5-speed: 3.166 / 1.904 / 1.310 / 0.969 / 0.815 × final
// drive 3.941 (≈ 3000 rpm at 70 mph in 5th). The old table (C60 numbers × 4.312) put real 4th in
// 5th's window and real 5th outside every window, so 4th never showed and 5th read as neutral.
// Changing this table discards the ratios the firmware learned and saved for the old one.
static const float GEAR_RATIOS[] = { 12.48f, 7.50f, 5.16f, 3.82f, 3.21f };
#define NUM_GEARS             5

#define ENGINE_DISPLACEMENT_L 1.794f   // 1ZZ-FE
#define REDLINE_RPM           6400
#define SHIFT_LIGHT_RPM       6000     // all screens flash above this; 0 = off
#define ECO_UPSHIFT_RPM       2800     // "shift up" hint on the RPM screen; 0 = off

// The 2006 Corolla doesn't report fuel level over OBD (range is estimated from fuel burned)
#define TANK_GAL              13.2f
#define LOW_FUEL_GAL          1.8f     // warn below this

// Odometer. To re-sync with the dash: set this to what the car's odometer reads and
// re-flash. A changed value is detected at boot and replaces the stored total.
#define STARTING_ODOMETER     342812.6
// Multiplier on the OBD speed when counting miles. The car reports whole km/h (fraction dropped),
// so 1.0 read ~1% low: 15.2 mi counted vs 15.4 on the dash (Nov 2026). Re-check over a long trip:
// new = old × (car's trip meter miles / CarCoach miles over the same drive).
// 1.010 then read slightly ahead of the dash (Dec 2026): halved to 1.005.
#define ODO_CORRECTION        1.005
