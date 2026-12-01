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
- [x] Owner asked (Nov 2026): M3 brass inserts + countersunk plate screws (robot conventions), screen screws, editable model with lots of options (bottom curve, USB-C size/height, window edge), better printing
- [x] v4: pod.py + pod_settings.toml + presets/ (build123d → STEP/STL; OpenSCAD install declined, owner edits settings and opens STEP in Onshape)
- [x] v4 checks: fit, screen insertion, screws, printability, for the defaults and all 10 presets (all pass; buttons.location = "rear_wall" does not fit at depth 53)
- [x] Owner: USB-C centred → ESP32 moved against the right wall (USB end toward the middle), socket flange on the outside (robot convention, was wrongly inside), button clearance reported per button (right one 1.5 mm, others 6.1)
- [x] Owner's USB is a cable through the back (no socket) → `cable_through` preset (slot + strain-relief tie bridge); recommended buying a data-capable panel-mount extension (default). Bottom plate screws moved to ±22.1 (8 total) to clear the centred USB.
- [x] Owner doesn't want an extension → default is a 16 × 9 cable pass-through slot (centred, 8 mm up) + strain-relief tie bridge at (-12, 42); panel socket kept as presets/panel_socket.toml
- [x] Owner prints in CC3D PETG-CF: fit-test pieces (test1-4) generated each run; PETG-CF settings in README
- [x] Mirror ESP32 holder on the left wall (both_sides), both positions fit-checked
- [x] Flush back plate (plate.style = "flush"): one continuous wedge, plate = back 3 mm, rounded back edges, seam groove; plate prints inside face down
- [x] New renderer (render.py: numpy z-buffer, outlines); previews: outside, exploded, inside, cutaway, plate, test pieces
- [x] Owner: flush wasn't what they meant → inset plate (robot-head style): recess + frame + 0.3 gap, seat 3 mm down (supports only there when printed on its back), 5 screws (top row + bottom middle), test5 recess corner piece
- [x] Even screw pattern: 4 top + 4 bottom, M3×8 into short M3×4 inserts (bottom bosses clear the ESP32); curve gauges (test6) for the column; STLs exported with finer curves
- [x] Screwdriver access to the tab screws: back cover wraps down over the lower back wall (L-shaped, wrap_rear), 4 screws top + 4 straight into the strip, cable in a notch; whole back opens. (Tool holes kept as an option without wrap.)
- [x] Owner picked design B: top rounds into the sides (top_radius 14, inside r11, elliptical cover corners, corner screws on the curve)
- [x] Test prints: ESP32 holder didn't fit (size was a guess, rested on the pin solder, fixed hook blocked it) → 50 × 28 from the robot calipers, corner cradles + side guides + 2 hooks per end, board lowered to 9.5 mm (lowest with a straight USB-C plug); stubs added to the fit check
- [x] Bottom curve: owner's r250 gauge fits the column → curve_radius 250 (Velcro straight on the curve)
- [x] Snap-in screens option (mount = "snap", presets/snap_screens): tab-side hooks + top arm into the sloped wall; now the default (screws: presets/screw_screens)
- [x] Folders: out/print, out/test_pieces, out/onshape, out/presets/<name>/; reference/, old_versions/, tools/
- [ ] Owner: print test pieces + gauges, pick curve_radius, pick edge radius (r3/r4/r5 compared) (length/width/USB overhang) and the panel USB-C socket; pick window edge + bottom curve; print v4, report fit
