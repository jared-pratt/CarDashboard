# CarCoach enclosure redesign — working plan

Status file for the enclosure work (so it can be resumed). Update the checklist as steps finish.

## Inputs
- Owner's current design: `Part Studio 1 - Part 1.step` (body), `Part Studio 2 - Part 1.step` (back plate), exported from Onshape.
- Photo: pod sits on top of the steering-column shroud (slightly convex), held with Velcro; currently blocks the lower part of the cluster; glossy front shows glare.
- Displays: Hosyond 1.28" GC9A01 round modules. PCB Ø38 round + tab, 45.5 total height; glass/BL Ø35.6, active Ø32.4; 2× Ø2.0 holes on the tab (19.26 apart, tab 22.92 wide); PCB 1.6 + TFT 1.5; 7-pin 2.54 header pointing backward (~11.5 mm) with Dupont jumpers.
- ESP32: "NodeMCU-32" 38-pin USB-C dev board (~55 × 28 mm), jumper wires, USB-C cable plugs in at the back.
- Buttons: Gebildet 7 mm panel-mount momentary (Ø7 mounting hole, ~4 mm thread, 18 mm body behind panel, nut ~Ø10 hex). Currently on the back.

## Owner decisions
- Layout: gentle arc — centre faces the driver, outer two angled ~12° toward the driver.
- Mount: column-shroud top with Velcro (slight curve — concave base saddle, Velcro recess).

## Design goals
1. Precise display cradles: located by the PCB outline + M2 screws through the tab holes, flex-cable relief, header clearance, glass sits flush behind a thin matte bezel lip.
2. Lower / slimmer than the current pod so it hides less of the cluster.
3. Printable without supports on a Flashforge (Orca): bezels face-down, body upside-down, plate flat.
4. ESP32 bay with USB-C lined up to a rear cutout; wire channels; 3 × Ø7 button holes thinned to ~2.5 mm.
5. Parametric (`build_enclosure.py`), STEP for Onshape + STL for printing, PNG previews.

## Checklist
- [x] Measure owner's STEP files (142×57×50, 3 mm front wall, Ø41→35 chamfered openings 44.2 apart, 40° rear plate)
- [x] Write build_enclosure.py (build123d) with all dimensions as parameters
- [x] Generate STEP + STL + preview renders; fit check OK (hardware vs parts, parts vs parts, screw length)
- [x] Commit cad/ (exclude .venv, out/) and report to owner with print settings
- [x] Owner rejected the arc (v2): wants their straight design improved → improve_design.py (v3)
- [x] v3 printability: body prints support-free on its back rim, plate flat, clamps flat
- [ ] Owner: where does the ESP32 sit? (add a holder for it), print v3, report fit
