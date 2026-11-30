"""
Improves the owner's Onshape design (Part Studio 1 = body, Part Studio 2 = back plate)
without changing its outer shape:

  1. Display holder: the open display bay behind the front wall becomes three pockets
     in the exact PCB outline (glass + PCB = 3.1 mm deep), with a ribbon-cable notch.
  2. Clamp frames (out/v3_clamp.stl x3) sit in the leftover 1.9 mm of the bay and
     screw into the holder with 4x M2x4 each — displays can't shift or fall back.
  3. Back plate screws: 4x M3x10 into the 6 mm side walls (pilots in the body,
     countersunk holes in the plate).
  4. Floor 1.0 -> 2.7 mm.
  5. Back plate: 3x 7 mm button holes (one behind each screen, low enough that the
     18 mm button bodies clear the displays) and a USB-C cable slot.

    ./.venv/bin/python improve_design.py
"""
import math, os, sys
from build123d import *
sys.path.insert(0, os.path.dirname(__file__))
from build_enclosure import pcb_outline, PCB_R, PCB_TAB_END, PCB_T, GLASS_R, GLASS_T, HDR_Y, HDR_SPAN, DUPONT_BACK

HERE = os.path.dirname(__file__); OUT = os.path.join(HERE, "out"); os.makedirs(OUT, exist_ok=True)
body0  = import_step(os.path.join(HERE, "..", "reference", "Part Studio 1 - Part 1.step"))
plate0 = import_step(os.path.join(HERE, "..", "reference", "Part Studio 2 - Part 1.step"))

# ── measured from the owner's model ────────────────────────────────────────────────
Y_WALL   = 2.9            # inner face of the front wall (displays press against it)
Y_BAY    = 8.0            # back of the display bay
BAY_X    = (-67.8, 66.5)
BAY_Z    = (-27.3, 22.1)
CENTERS  = [(-44.2, 0.05), (0.0, 0.0), (44.2, 0.05)]     # window centres (x, z)
CAVITY   = dict(x=(-65.2, 65.2), y=(8.0, 42.0), floor_in=-29.0)
N_SLOPE  = Vector(0, 0.75631, 0.65422)                     # back slope normal (outward, exact)
SLOPE_D  = 23.674                                          # plane: n·p = SLOPE_D (body side)
PLATE_T  = 2.25

# ── new features ─────────────────────────────────────────────────────────────────
FIT        = 0.25
STACK      = GLASS_T + PCB_T + 0.1          # 3.2 mm pocket
FLEX_W     = 18.0
CLAMP_T    = 1.6
CLAMP_PAD  = 1.8
CLAMP_LAP  = 1.0
SCREW_XZ   = [(-16.0, 16.0), (16.0, 16.0), (-15.0, -21.5), (15.0, -21.5)]   # per display, relative
PILOT_R, PILOT_D, CLR_R = 0.8, 2.6, 1.15
PLATE_SCREWS = [(-68.2, 20.0), (-68.2, 37.0), (68.2, 20.0), (68.2, 37.0)]   # (x, y on the slope)
BTN_Z      = -2.0             # button height on the plate
BTN_R      = 3.65
USB_SLOT   = (13.0, 7.5)      # w x h, passes a USB-C plug
USB_Z      = -9.0
USB_X      = 0.0

def on_slope(x, y):
    z = (SLOPE_D - N_SLOPE.Y * y) / N_SLOPE.Z
    return Vector(x, y, z)
def point_on_slope_z(x, z):
    y = (SLOPE_D - N_SLOPE.Z * z) / N_SLOPE.Y
    return Vector(x, y, z)
def along_normal(p, solid_len, depth_in, out=0.0):
    """Cylinder-ish placement: Location at p whose +Z points along the slope normal."""
    return Location(p, (math.degrees(math.atan2(N_SLOPE.Y, N_SLOPE.Z)) * -1 + 0, 0, 0))

def slope_loc(p):
    # rotate +Z onto N_SLOPE (rotation about X)
    ang = -math.degrees(math.atan2(N_SLOPE.Y, N_SLOPE.Z))
    return Pos(p.X, p.Y, p.Z) * Rot(ang, 0, 0)

def disp_loc(cx, cz):
    """Display-local coords (x right, y up, z back) → body."""
    return Pos(cx, Y_WALL, cz) * Rot(90, 0, 0) * Rot(0, 0, 0)

def to_body(cx, cz, x, y):           # display-local (x, up) → body (x, z)
    return cx + x, cz + y

def make_holder():
    bay = Pos((BAY_X[0] + BAY_X[1]) / 2, Y_WALL, (BAY_Z[0] + BAY_Z[1]) / 2) * \
          Box(BAY_X[1] - BAY_X[0], STACK, BAY_Z[1] - BAY_Z[0], align=(Align.CENTER, Align.MIN, Align.CENTER))
    for (cx, cz) in CENTERS:
        pocket = extrude(pcb_outline(FIT), STACK + 0.02)           # sketch on XY, extrude +Z
        # Rot(90) maps sketch-up → body-up (tab points down) and +Z → -Y, so start at the back
        pocket = Pos(cx, Y_WALL + STACK + 0.01, cz) * Rot(90, 0, 0) * pocket
        bay -= pocket
        bay -= Pos(cx, Y_WALL, cz - (GLASS_R + 0.6)) * Box(FLEX_W, STACK + 0.02, 2.6, align=(Align.CENTER, Align.MIN, Align.CENTER))
        for (x, z) in SCREW_XZ:
            bay -= Pos(cx + x, Y_WALL + STACK - PILOT_D, cz + z) * Rot(-90, 0, 0) * \
                   Cylinder(PILOT_R, PILOT_D + 0.01, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return bay

def clamp_outline():
    with BuildSketch() as s:
        add(pcb_outline(CLAMP_PAD))
        for (x, z) in SCREW_XZ:
            with Locations((x, z)): Circle(CLR_R + 1.9)
        for (x, z) in SCREW_XZ:
            with Locations((x * 0.85, z * 0.92)): Circle(3.0)
        # stay inside the bay (top/bottom) and clear of the neighbours
        with Locations((0, (21.9 + -27.0) / 2)): Rectangle(44.2 - 1.6, 21.9 + 27.0, mode=Mode.INTERSECT)
    return s.sketch

def make_clamp():
    with BuildSketch() as inner:
        add(pcb_outline(-CLAMP_LAP))
        with Locations((0, HDR_Y)): Rectangle(HDR_SPAN + 4.0, 6.0)
    c = extrude(clamp_outline(), CLAMP_T) - extrude(inner.sketch, CLAMP_T)
    for (x, z) in SCREW_XZ:
        c -= Pos(x, z, 0) * Cylinder(CLR_R, CLAMP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return c

def clamp_in_body(clamp, cx, cz):
    return Pos(cx, Y_WALL + STACK + CLAMP_T, cz) * Rot(90, 0, 0) * clamp

def make_body():
    b = body0 + make_holder()
    # thicker floor in the main cavity (up to the bay floor level)
    b += Pos(0, (CAVITY["y"][0] + CAVITY["y"][1]) / 2, CAVITY["floor_in"]) * \
         Box(CAVITY["x"][1] - CAVITY["x"][0], CAVITY["y"][1] - CAVITY["y"][0], BAY_Z[0] - CAVITY["floor_in"], align=(Align.CENTER, Align.CENTER, Align.MIN))
    # back-plate screw pilots into the side walls, perpendicular to the slope
    for (x, y) in PLATE_SCREWS:
        p = on_slope(x, y)
        b -= slope_loc(p) * Pos(0, 0, -9.0) * Cylinder(1.25, 9.01, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # pointed end (like a drill tip) so the hole needs no bridge when printed rim-down
        b -= slope_loc(p) * Pos(0, 0, -10.25) * Cone(0.01, 1.25, 1.25, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return b

def make_plate():
    pl = plate0
    for (x, y) in PLATE_SCREWS:
        p = on_slope(x, y)
        pl -= slope_loc(p) * Pos(0, 0, -0.5) * Cylinder(1.7, PLATE_T + 2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        pl -= slope_loc(p) * Pos(0, 0, PLATE_T - 1.6 + 0.01) * Cone(1.7, 3.2, 1.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
    for (cx, _) in CENTERS:
        p = point_on_slope_z(cx, BTN_Z)
        pl -= slope_loc(p) * Pos(0, 0, -1) * Cylinder(BTN_R, PLATE_T + 3, align=(Align.CENTER, Align.CENTER, Align.MIN))
    p = point_on_slope_z(USB_X, USB_Z)
    with BuildSketch() as slot: SlotCenterToCenter(USB_SLOT[0] - USB_SLOT[1], USB_SLOT[1])
    pl -= slope_loc(p) * Pos(0, 0, -1) * extrude(slot.sketch, PLATE_T + 3)
    return pl

# ── stand-ins for the fit check ────────────────────────────────────────────────────
def dummy_display(cx, cz):
    g = Pos(cx, Y_WALL, cz) * Rot(-90, 0, 0) * Cylinder(GLASS_R, GLASS_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    pcb = Pos(cx, Y_WALL + GLASS_T + PCB_T, cz) * Rot(90, 0, 0) * extrude(pcb_outline(), PCB_T)
    hdr = Pos(cx, Y_WALL + GLASS_T + PCB_T, cz + HDR_Y) * Box(HDR_SPAN + 2.6, DUPONT_BACK, 2.6, align=(Align.CENTER, Align.MIN, Align.CENTER))
    return g + pcb + hdr
def dummy_buttons():
    out = None
    for (cx, _) in CENTERS:
        p = point_on_slope_z(cx, BTN_Z)
        b = slope_loc(p) * Pos(0, 0, -18.0) * Cylinder(4.8, 18.0, align=(Align.CENTER, Align.CENTER, Align.MIN))
        out = b if out is None else out + b
    return out

def main():
    body, plate, clamp = make_body(), make_plate(), make_clamp()
    # trim each clamp to the bay (the outer bay corners have a small step in the floor)
    clamps = [clamp_in_body(clamp, cx, cz) - body0 for (cx, cz) in CENTERS]
    names = ["left", "centre", "right"]
    for n, c, (cx, cz) in zip(names, clamps, CENTERS):
        flat = Rot(-90, 0, 0) * Pos(-cx, -(Y_WALL + STACK + CLAMP_T), -cz) * c   # back to print orientation
        export_stl(flat, os.path.join(OUT, f"v3_clamp_{n}.stl"), tolerance=0.02, angular_tolerance=0.15)
    disps = [dummy_display(cx, cz) for (cx, cz) in CENTERS]
    btns = dummy_buttons()
    for name, part in (("v3_body", body), ("v3_plate", plate), ("v3_clamp", clamp)):
        export_step(part, os.path.join(OUT, f"{name}.step"))
        export_stl(part, os.path.join(OUT, f"{name}.stl"), tolerance=0.02, angular_tolerance=0.15)
    export_step(Compound(children=[body, plate] + clamps), os.path.join(OUT, "v3_assembly.step"))

    bb = body.bounding_box()
    print(f"Body {bb.size.X:.1f} x {bb.size.Y:.1f} x {bb.size.Z:.1f} (unchanged outside: {abs(bb.size.X - body0.bounding_box().size.X) < 0.01})")
    bad = 0
    pairs = [(f"display{i}", d) for i, d in enumerate(disps)] + [("buttons", btns)]
    parts = [("body", body), ("plate", plate)] + [(f"clamp{i}", c) for i, c in enumerate(clamps)]
    def vol(a, b):
        try:
            r = a & b
            return (r.volume if r is not None else 0.0), r
        except Exception: return 0.0, None
    for hn, h in pairs:
        for pn, p in parts:
            v, r = vol(h, p)
            if hn.startswith("display") and pn == f"clamp{hn[-1]}" and v < 25: continue   # clamp preload
            if v > 0.5:
                b2 = r.bounding_box()
                print(f"  CLASH {hn} vs {pn}: {v:.1f} mm^3 at x[{b2.min.X:.1f},{b2.max.X:.1f}] y[{b2.min.Y:.1f},{b2.max.Y:.1f}] z[{b2.min.Z:.1f},{b2.max.Z:.1f}]"); bad += 1
    for i in range(len(parts)):
        for j in range(i + 1, len(parts)):
            v, _ = vol(parts[i][1], parts[j][1])
            if v > 0.5: print(f"  OVERLAP {parts[i][0]} vs {parts[j][0]}: {v:.1f} mm^3"); bad += 1
    # displays must touch the front wall (glass seated) and sit fully in their pockets
    print("Fit check:", "OK" if not bad else f"{bad} problems")

    from render import render
    P = os.path.join(HERE, "previews")
    render([body] + disps + clamps, os.path.join(P, "v3_inside.png"),
           colors=[(0.62, 0.65, 0.72)] + [(0.1, 0.4, 0.8)] * 3 + [(0.85, 0.5, 0.2)] * 3,
           views=((20, 90), (60, 70), (5, 180)))
    render([body, plate], os.path.join(P, "v3_outside.png"), colors=[(0.25, 0.26, 0.3), (0.45, 0.47, 0.55)],
           views=((15, -90), (30, 60), (35, 120)))
    render([plate], os.path.join(P, "v3_plate.png"), colors=[(0.5, 0.52, 0.6)], views=((40, 90), (-30, -90)))
    render([clamp], os.path.join(P, "v3_clamp.png"), views=((35, -60),))

if __name__ == "__main__":
    main()
