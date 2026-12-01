# CarCoach enclosure

## v4 — editable pod (use this one)

Your pod's shape and layout (straight row of screens, flat front, sloped screw-on back), rebuilt
from a settings file so you can change anything and regenerate. **You edit
`pod_settings.toml`, not the CAD**: every size and option is there with a comment.

```
cd ~/Desktop/CarCoach/cad
./.venv/bin/python pod.py                              # → out/ (print/, test_pieces/, onshape/, report.txt) + previews/
./.venv/bin/python pod.py presets/screw_screens.toml   # a preset on top → out/presets/screw_screens/ (same layout)
./.venv/bin/python pod.py --window-styles              # also redraw previews/window_styles.png
```

Each run checks itself and writes `out/report.txt` (`out/presets/<name>/report.txt` for a preset):
- **Fit:** stand-ins for the screens (with jumpers), the ESP32 (jumpers, USB plug), the USB-C socket and the buttons, tested against every part.
- **Insertion:** each screen can be pushed straight into its pocket.
- **Screws:** clearance, countersink and thread engagement.
- **Printing:** overhang area for each orientation.

Read the report after a change; it names anything that collides and where.

### Folders
| Folder / file | What's in it |
|---|---|
| `pod.py`, `pod_settings.toml`, `render.py` | the generator, its settings, and the preview renderer |
| `presets/` | ready-made variations (below), each one checked |
| `out/print/` | **print these**: `body.stl` and `back_cover.stl` (plus clamps with `clamp_mount`), already turned to the right orientation |
| `out/test_pieces/` | small fit-test pieces and the bottom-curve gauges, see "Test pieces first" |
| `out/onshape/` | `body.step`, `back_cover.step`, `assembly.step` for Onshape (*Insert → Import*), plus plain STLs |
| `out/report.txt` | fit, screw and print checks for the last run |
| `out/presets/<name>/` | the same four things for a preset run |
| `previews/` | renders of the current design (`previews/presets/<name>/` for presets) |
| `reference/` | your original Onshape exports and the photo render they were measured from |
| `old_versions/` | the v2 arc and v3 scripts and their renders (history only) |
| `tools/` | one-off inspection scripts used while measuring your STEP files |

`out/` and `previews/presets/` are generated (not in git); run `pod.py` to rebuild them.

| Preview | Shows |
|---|---|
| `previews/pod_outside.png`, `pod_exploded.png`, `pod_inside.png`, `pod_cutaway.png`, `pod_plate.png`, `pod_test_pieces.png` | renders: outside with the screens in, inside with the plate off and the hardware coloured, a cut through the right screen + button, the plate both sides. Drawn by `render.py`, a small z-buffer renderer (numpy only) with outlines |
| `previews/window_styles.png` | the 5 window-edge options, close-up + cut-through profile |
| `previews/pod_screen_mount.png` | one screen pocket with its 2 tab screws and lip |

### What changed vs. your pod
- **Back plate screws:** M3 countersunk into **M3 × 5.7 brass heat-set inserts**, laid out the way the robot does it:
  - Ø4.0 × 6.7 insert holes, then a 45° step to a Ø2.6 pilot so a longer screw can't bottom out.
  - 90° countersinks Ø6.4 × 1.9 in a 3 mm plate, so the heads sit flush.
  - 8 screws into the plate's seat, 4 along the top and 4 along the bottom. Ø8 bosses square to the back.
- **Screens:**
  - Each one sits in a pocket shaped to its PCB outline.
  - 2 × M2 screws through the module's own tab holes, plus a 0.7 mm lip over the far edge.
  - The tab sits on solid plastic, so the screws clamp the PCB, not the glass.
  - To fit one: slide it 1 mm toward its tab, push it in, slide it back under the lip, screw it down.
  - Other ways to hold them: printed clamps (`clamp_mount` preset) or heat-set inserts (`screen_inserts` preset).
- **ESP32 holder:**
  - The board lies flat right behind the screens, module side down, pins up, against the right wall with its USB-C facing the middle.
  - That keeps the middle of the back free for the USB-C socket and its cable.
  - The screens' jumpers run under it, and its own jumpers point up into the space under the back.
  - It sits on 4 corner ledges, placed outside the pin rows and the module so nothing presses its EN/BOOT buttons.
  - Fixed hooks out of the right wall hold one end, snap hooks the other.
- **USB-C** (centred, low on the back, 8 mm above the column):
  - Your cable goes straight through a 16 × 9 mm round-ended hole and plugs into the ESP32 inside. That's big enough to push almost any straight USB-C plug through (`usb.slot` to change it).
  - A zip-tie bridge just inside the hole, so a tug on the cable can't pull on the ESP32's port.
  - The `panel_socket` preset is there if you ever want a panel-mount extension instead.
  - The fit check gives the cable 9.5 mm of straight room inside before it has to bend.
  - `usb.x` / `usb.z` move it; the report tells you the lowest it can go (7.3 mm).
  - Other options: the ESP32's own port through the side (`direct_usb` preset, no extension cable), a plain cable slot, or a hole in the plate.
- **Buttons:**
  - On the back plate, one behind each screen (matches BTN1/2/3 = left/centre/right).
  - The plate is thinned to 2 mm around each one so the nut gets enough thread.
  - The check models each as Ø9.6 × 18 mm plus 6 mm for the soldered wires, and the report gives each one's clearance.
  - Left and centre have 6.1 mm. The right one sits between the ESP32's two pin rows with 1.5 mm to the generous jumper stand-ins (see `previews/pod_cutaway.png`).
- **Top:** rounds smoothly into the sides (`shape.top_radius`, r14; the inside follows so the walls stay 3 mm; the back cover's top corners and corner screws follow the curve). `top_radius = 0` gives the square-shouldered version.
- **Shape:** same width and height, 53 mm deep (yours 50) so the ESP32's jumpers fit under the back. The back slopes 48° (yours ≈ 49°), and the outside edges are r5 (yours r8 left the corners < 1 mm thick).
- **Bottom:** 1 mm Velcro recess, or a concave curve to match your column (`bottom.curve_radius`, with how to measure it in the comment).
- **Cable-tie bridges** on the floor for the jumper bundles.

### Presets (`./.venv/bin/python pod.py presets/<name>.toml`)
| Preset | What |
|---|---|
| `screw_screens` | screens held by 2 × M2 screws each + a lip, instead of snapping in (the default now: hooks grip each tab's sides and a springy arm from the top wall grips the top edge; push in until it clicks, made to go in once) |
| `no_velcro_pocket` | plain bottom, no Velcro pocket (stick it straight on) |
| `curved_bottom` | concave bottom (R300 left-right) for a rounded column shroud (your settings now use R250, matched with the gauge) |
| `window_fillet` / `window_bezel` / `window_inset` / `window_plain` | the other window edges (default is the 45° chamfer) |
| `low_usb` | USB-C hole at the lowest spot on the back (7.3 mm) |
| `panel_socket` | panel-mount USB-C extension instead of the cable hole (flange outside in a 1 mm recess, 2 × M2 + nuts) |
| `direct_usb` | no extension: the ESP32 moves to the right wall, its own port pokes through |
| `clamp_mount` | screens held by printed clamps (4 × M2 each) instead of tab screws |
| `screen_inserts` | tab screws go into M2 heat-set inserts instead of self-tapping |
| `sharper_look` | r3 chamfered outside edges, plain windows |

You can stack them: `pod.py presets/curved_bottom.toml presets/window_fillet.toml`.

### Test pieces first (in your real filament)
Every run also writes small test pieces, cut from the real model and already lying flat, plus a set of
bottom-curve gauges. Print them in the **same PETG-CF** as the final parts: about 50 g, roughly 3 hours. Cheaper PLA isn't a good
stand-in, because it shrinks and flows differently, and these fits are tenths of a millimetre.

| Piece | Check | If it's off |
|---|---|---|
| `test1_screen_pocket.stl` | a screen pushes straight in and clicks (both tab hooks + the top arm), sits tight against the front with no rattle, the window lines up with the lit area (`screw_screens` preset: slides under the lip, both M2×5 bite) | tight → `displays.pocket_fit` 0.3–0.35; window off → `window_d` |
| `pod_test2_esp32_holder.stl` | the board clicks in on the ledges, doesn't rattle, nothing presses EN/BOOT | too stiff/loose → `esp32.hook_overlap` (0.6–1.0); board size → `esp32.length/width` |
| `pod_test3_usb_hole.stl` | (only without `wrap_rear`) your cable's plug pushes through | → `usb.slot` |
| `pod_test4_insert_screw_button.stl` | heat-set an insert, screw the plate piece on with an M3×8 countersunk: head sits flush; a button + nut fits | insert loose → `plate.insert_d` 3.9; head proud → `csk_depth` |
| `pod_test5_recess_corner.stl` | a top corner of the recess (with its seat and an insert boss) + the matching cover corner: the cover drops in flush with an even gap | tight → `plate.gap` 0.4; proud/sunk → `plate.thickness` |
| `pod_test7_cover_bottom_corner.stl` | a bottom corner: the bend and the lower strip, its ledges and a strip screw, + the matching cover corner | same as above |
| `pod_test6_curve_gauges.stl` | six thin strips with the pod's bottom profile: flat, R800, R500, R350, R250, R180 (labelled). Hold each across the steering column where the pod sits: the right one touches all the way along, without rocking on the middle and without a gap in the middle | set `bottom.curve_radius` to it (0 = flat), or use `presets/curved_bottom.toml`. Between two? Pick the flatter one, the Velcro takes up a little |

Fix the settings, re-run, then print the real thing.

### Printing (CC3D PETG-CF, Orca-Flashforge)
| Part | File | Orientation | Supports |
|---|---|---|---|
| body | `pod_body_print.stl` | lying on its back (already turned) | **only under the plate's seat inside the recess** (3 mm tall). Orca: Support → enable, *On build plate only*, threshold 50°, top Z distance 0.2 mm, 2 interface layers. Nothing else in the body needs it; the supports peel out of the recess and their marks are hidden under the plate. **Brim 5 mm** (only the frame touches the bed). |
| back cover | `pod_plate_print.stl` | sloped part outside face down (already turned): matte textured outside; the lower strip leans up at 48° | none |
| clamps (`clamp_mount` only) | `pod_clamp*.stl` | flat | none |

Start from Orca's generic PETG-CF profile, then set:
- **Nozzle: hardened steel.** Carbon fibre is abrasive and wears brass or plain stainless nozzles quickly. 0.4 is fine; 0.6 clogs less.
- **Dry the spool** first: 65 °C for 4–6 h. PETG-CF picks up moisture, which causes stringing and a rough finish.
- **Nozzle** 245 °C (spool says 245 ± 15), first layer 250 °C. **Bed** 75 °C, textured PEI (on smooth PEI use glue stick as a release layer, or PETG can tear the surface).
- **Cooling** 30 % (off for the first 3 layers, up to 60 % for bridges).
- **Speeds:**
  - outer wall 60 mm/s, inner walls 120, infill 150, first layer 30;
  - max volumetric speed about 12 mm³/s on a 0.4 nozzle.
- **Layers and fill:**
  - 0.2 mm layers (0.16 if you want the sloped back smoother);
  - **4 walls** (solid round every insert and screw);
  - 5 top / 5 bottom layers, 25 % gyroid infill;
  - seam aligned to the back.
- Brim: 5 mm on the body (only its frame touches the bed), none on the plate.
- **Heat-set inserts:** soldering iron at about 230 °C. Press each one straight down, slowly, and let it cool before you load it.

Heat: PETG-CF softens at roughly 75–80 °C. In front of the cluster under the dash hood it's fine. Avoid
leaving it in direct sun on top of the dash in summer. ASA would be the step up if it ever sags.

### Back cover: inset, wraps down the back (like the robot head)
`plate.style = "inset"` + `plate.wrap_rear = true` (default). The back cover is one L-shaped piece: the sloped back
plus the strip below it, down to a short border along the bottom (`plate.rear_border`).
- **Cover off:** the whole back is open, so you can screw the screens in straight from behind with a normal screwdriver, then fit the ESP32 and do the wiring.
- **Cover on:** it sits in a recess framed by the body: flush, a thin even gap (`plate.gap`, 0.3 mm), rounded corners, rounded outer back edges.
- **Seats:** the sloped part rests on a 10 mm seat along the top and thin ledges at the sides; the lower strip rests on ledges at the sides and along the bottom.
- **Screws:** 8 × M3 × 8 countersunk into short M3 × 4 heat-set inserts. 4 go along the top of the slope, and 4 go straight into the lower strip at the same left-right spots.
- **Cable:** it sits in a notch in the cover's bottom edge, so the cover comes off without unplugging anything.
- **Other looks:** `wrap_rear = false` gives a plate on the slope only, with screwdriver holes in the lower back wall (`displays.tool_holes`). `"flush"` and `"on_top"` are the earlier plates.

### ESP32: either side
There's a holder on the right wall (default) and a mirror-image one on the left (`esp32.both_sides`).
Use whichever lets your jumpers reach better. Either way, its USB-C end faces the middle. Both
positions pass the fit check; the button over the board gets 1.5 mm to the jumper stand-ins.

### Hardware
8 × M3 × 8 countersunk + 8 × M3 × 4 (short) heat-set inserts (plate) · no screws for the screens (snap-in; 6 × M2 × 5 with the `screw_screens` preset)
· your USB-C cable + 1 zip tie · 3 × 7 mm buttons · Velcro.

### Assembly
1. Pull the supports out of the recess, then heat-set the 8 M3 × 4 inserts into the seat (iron straight down).
2. Screens (cover off, back wide open): tab **down**, square to its window, push straight in until the tab hooks and the top arm click. It's meant to go in once, so check the screen works first. Plug their jumpers in. (`screw_screens`: slide each 1 mm toward its tab, push in, slide up under the lip, then 2 × M2 × 5 through the tab holes.)
3. Lay the USB-C cable in from the back and zip-tie it to the bridge inside, leaving enough slack to reach the ESP32 and to drop it into the cover's notch.
4. ESP32 module side **down**, USB-C toward the middle: set it on the four corner seats and press straight down until both ends click. To take it out, pull one end's two hooks outward and lift. Plug in the jumpers and the USB-C cable.
5. Buttons through the plate (nut inside), wire them, then fit the cover (cable in its notch) and screw it down with 8 × M3 × 8.

### Measure before printing
The ESP32 size is a guess: set `esp32.length`, `width` and `usb_overhang`. Check your
USB-C plug fits the 16 × 9 hole (`usb.slot`). Then re-run and read the report.

---

## v3 — your design, improved

`old_versions/improve_design.py` takes your Onshape exports (`reference/Part Studio 1/2 - Part 1.step`) and adds
features **without changing the outside** (still 142.4 × 50 × 57 mm, flat front, sloped back plate):

1. **Display holder** — your open display bay now has three pockets in the exact PCB outline
   (glass + PCB, 3.2 mm deep) with a ribbon-cable notch, so each screen sits square in its window.
2. **Clamps** (`v3_clamp_left/centre/right.stl`) fit in the 1.9 mm left at the back of the bay and
   screw in with 4 × M2 × 4 each. No glue; a display can't shift or fall back.
3. **Back plate screws** — 4 × M3 × 10 countersunk into your 6 mm side walls.
4. **Floor** 1.0 → 2.7 mm (the old one was thin enough to crack).
5. **Back plate** — 3 holes for the 7 mm buttons (one behind each screen, low enough that the
   18 mm button bodies clear everything) and a 13 × 7.5 mm slot the USB-C cable passes through.

```
cd ~/Desktop/CarCoach/cad && ./.venv/bin/python improve_design.py   # → out/v3_*.stl / .step + fit check
./.venv/bin/python printability.py out/v3_body.step                  # overhang report per orientation
```

### Printing v3 (PETG or ASA — PLA softens in a hot car)

| File | Orientation | Supports |
|---|---|---|
| `out/v3_body.stl` | **on its sloped back rim** (in Orca: *Lay on face* → click the open back edge) | **none** |
| `out/v3_plate.stl` | inside face down | none |
| `out/v3_clamp_left/centre/right.stl` | flat | none |

Measured with `printability.py`: lying on the back rim, nothing on the body overhangs more than
50° (0 mm² needing support), it's only 40 mm tall, and 3,600 mm² sits on the bed. The other ways
need support: front-down ≈ 5,500 mm² (the inside of the lower back wall becomes a 16 mm ceiling),
upright ≈ 3,200 mm² (the 12 mm ledge under the top). Bonus: the front prints as an angled surface,
so it comes out matte instead of glossy — less glare than your current face-down print.

### Hardware
12 × M2 × 4 (clamps) · 4 × M3 × 10 countersunk self-tapping (plate) · 3 × 7 mm momentary buttons.

### Assembly
1. Drop each display in glass-first, tab pointing **down** (same orientation as now — no firmware change).
2. Clamp over the back of each (left/centre/right files), 4 × M2 × 4.
3. Buttons through the plate, nut on the inside. Feed the USB-C cable through the slot.
4. Plate on with 4 × M3 × 10.

---

## v2 — arc alternative (not used)

Parametric pod for the three 1.28" GC9A01 displays + ESP32, generated by
`old_versions/build_enclosure.py` (build123d). Your original Onshape exports are in
`reference/`.

```
cd ~/Desktop/CarCoach/cad
./.venv/bin/python build_enclosure.py      # → out/*.step, out/*.stl, previews/*.png + fit report
```

The script ends with an automatic fit check: stand-in models of the displays (with
Dupont plugs), the ESP32 (on edge, with jumpers), and the buttons are tested
against every printed part, and the printed parts against each other. It prints
`Fit check: OK` when nothing overlaps.

## What changed vs. your current pod

| | current | v2 |
|---|---|---|
| Size (W × H × D) | 142 × 57 × 50 | 144 × 56 × 74 (depth only at the centre bump) |
| Layout | flat row | gentle arc, outer screens turned 12° toward you |
| Displays | pressed behind the wall | own tile + clamp, located by the PCB outline, 4 screws each |
| Front finish | glossy (printed face-down on smooth plate) | matte tiles, glass recessed 2.6 mm (less glare) |
| ESP32 | loose | on edge in a slotted holder, USB-C lined up with a port + plug recess |
| Buttons | — | 3 × Ø7.3 holes for the 7 mm momentary buttons, room for their 18 mm bodies |
| Base | — | screw-on floor plate, flat underside for the Velcro |

## Parts and printing (PETG or ASA — PLA softens in a hot car)

| File | Qty | Orientation | Supports |
|---|---|---|---|
| `out/tile.stl` | 3 | **front face down** on a textured PEI plate (matte) | yes, *build plate only* — only under the flange ears, hidden once assembled |
| `out/clamp.stl` | 3 | flat | no |
| `out/body_print_upside_down.stl` | 1 | as exported (top on the plate) | yes, *build plate only* — only inside the 3 round openings |
| `out/floor.stl` | 1 | flat, posts up | no |

0.2 mm layers, 3 walls, 20 % infill works. If you'd rather have no supports on the
tiles, print them back-down instead (the front then gets a top-surface finish).

Import `out/*.step` (or `assembly.step`) into Onshape to edit or check against your car.

## Hardware

- 12 × M2 × 5 mm screws (self-tapping or plain machine screws into the 1.6 mm pilots) — clamps
- 6 × M3 × 8 mm self-tapping screws — floor plate
- 3 × 7 mm panel-mount momentary buttons (Gebildet) + their nuts
- Velcro on the floor plate

## Assembly

1. Put each display into a tile, glass first: the round glass drops into the front pocket and
   the PCB outline (with its tab pointing **down**) drops into the pocket behind it. The
   ribbon-cable notch is on the tab side.
2. Lay a clamp over the back (its cut-out clears the header pins).
3. From inside the body, push the tile's round front through its opening until the flange
   sits flat on the wall, then drive 4 × M2 × 5 through clamp → tile → wall. A stubby
   screwdriver fits behind each screen. Don't use longer than 5 mm or the tip can mark the front.
4. Fit the buttons through the rear holes (nut on the inside).
5. Slide the ESP32 into the floor's slotted posts on its edge (module side facing right,
   pins facing left, USB-C toward the back), plug in the jumpers.
6. Close the floor with 6 × M3 × 8. Check the USB-C plug seats fully in the rear recess.

The displays keep the same orientation as now (tab down), so no firmware change is needed.

## Measure before printing

The two dimensions I couldn't measure are your ESP32 board and how the USB-C sits on it.
Check `ESP_L`, `ESP_W`, `ESP_USB_OUT` near the top of `build_enclosure.py` against yours
(calipers: board length without the USB-C, width, how far the USB-C sticks out) and re-run.
Everything else (spacing `S`, arc angle `ARC`, wall thicknesses, button hole size, depth)
is a named parameter there too.
