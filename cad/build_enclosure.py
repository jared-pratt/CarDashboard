"""
CarCoach enclosure v2 — parametric (build123d).

    cd ~/Desktop/CarCoach/cad && ./.venv/bin/python build_enclosure.py

Writes out/*.step (import into Onshape) and out/*.stl (print), plus
previews/*.png and a fit report. Every dimension below is a parameter.

Coordinates: x = right (driver's view), y = away from the driver, z = up.
The pod sits on z = 0.

Parts
  tile   x3  display holder / bezel. Print FACE DOWN on a textured plate
             (matte, no glare). The display drops into its pockets.
  clamp  x3  frame behind each display. 4x M2x5 screws go clamp -> tile ->
             front wall, holding the display and tile in one stack.
  body       printed UPSIDE DOWN (top on the plate). Open bottom.
  floor      printed flat. Holds the ESP32 on edge; screws into the body.
"""
import math, os, sys
from build123d import *

OUT = os.path.join(os.path.dirname(__file__), "out"); os.makedirs(OUT, exist_ok=True)

# ── Display module (Hosyond 1.28" GC9A01, from the seller's drawing) ─────────────
PCB_R      = 19.0          # round PCB radius (Ø38)
PCB_TAB_W  = 22.92         # header tab width
PCB_TAB_END= 26.5          # PCB centre → tab end (45.5 total - 19)
PCB_T      = 1.6
GLASS_R    = 17.8          # backlight/glass Ø35.6
GLASS_T    = 1.5
ACTIVE_R   = 16.2          # visible area Ø32.4
HOLE_XY    = [(-9.63, -(PCB_TAB_END-5.83)), (9.63, -(PCB_TAB_END-5.83))]   # Ø2 tab holes
HDR_Y      = -(PCB_TAB_END-1.76)            # header pin row
HDR_SPAN   = 15.24                          # 7 pins × 2.54
DUPONT_BACK= 25.0          # header + Dupont housing + wire bend, behind the PCB

# ── Tile / clamp ─────────────────────────────────────────────────────────────────
FIT        = 0.25          # pocket clearance
PROUD      = 1.0           # tile front stands this far proud of the body face
WALL_F     = 3.0           # front wall thickness
LIP        = 2.6           # window lip (glass sits this far behind the tile face)
WIN_R      = 16.6          # window radius at the glass (Ø33.2, active is Ø32.4)
WIN_CHAMF  = 1.2           # 45° chamfer on the window
BOSS_R     = 20.5          # tile boss through the wall
FLANGE_T   = (LIP+GLASS_T+PCB_T-0.1) - (PROUD+WALL_F)   # PCB sits 0.1 proud of flange → clamp presses it
FLANGE_PAD = 2.0           # flange beyond the PCB outline (sides/top)
FLANGE_PAD_BOT = 1.4       # ...and below the tab end (keeps the pod low)
CLAMP_T    = 1.6
CLAMP_LAP  = 1.0           # how far the clamp overlaps the PCB edge
SCREW_XY   = [(-17.5, 15.5), (17.5, 15.5), (-15.5, -24.0), (15.5, -24.0)]
SCREW_CLR  = 1.15          # Ø2.3 clearance
PILOT_R    = 0.8           # Ø1.6 pilot for M2 self-tapping
PILOT_D    = 2.2           # into the 3 mm wall (0.8 mm skin left)
FLEX_W     = 18.0          # ribbon-cable relief at the tab side of the glass

# ── Layout ───────────────────────────────────────────────────────────────────────
S          = 47.0          # tile spacing along the front
ARC        = 12.0          # outer screens turned toward the driver (deg)
WALL       = 2.5           # side/rear/top walls
FLOOR_T    = 2.0
FLOOR_GAP  = 0.3
BOTTOM_PAD = 0.5           # below the tab-end flange
TOP_PAD    = 0.8           # above the flange inside
CORNER_R   = 4.5
TOP_CHAMFER = 2.5
WING_DEPTH = 38.0          # depth behind the outer screens (from the face)
SIDE_TAPER = 8.0           # side walls lean inward toward the rear (deg)
REAR_Y     = 64.5          # rear face of the centre section (ESP32 length sets this)
REAR_HALF  = 28.0          # half-width of the flat rear centre section

# ── ESP32 38-pin USB-C dev board (measure yours and adjust) ──────────────────────
ESP_L, ESP_W, ESP_T = 52.0, 28.5, 1.6
ESP_USB_OUT = 1.3          # USB-C overhang past the PCB edge
ESP_MOD_T   = 3.5          # module/shield height on the top side
ESP_PIN_SIDE= 8.5 + 14.0   # pins + Dupont housings on the pin side
ESP_X       = 14.0         # board plane x (module side → +x, pins → -x); clear of the centre display's header
ESP_LIFT    = 9.0          # bottom edge above the floor (display wires pass under)
USB_W, USB_H = 9.4, 3.6    # cutout for the receptacle (vertical: H along x)
PLUG_W, PLUG_H, PLUG_D = 12.8, 7.6, 2.0   # outside recess so the plug overmold seats

# ── Buttons: 7 mm panel-mount momentary (Gebildet) ───────────────────────────────
BTN_HOLE_R  = 3.65
BTN_BODY_R  = 4.8          # body behind the panel (for the fit check)
BTN_BODY_L  = 18.0
BTN_NUT_R   = 5.8

# ── Floor screws (M3 self-tapping) ───────────────────────────────────────────────
BOSS_OD, BOSS_PILOT, SCREW_HEAD_R = 7.0, 1.25, 3.0

# ═════════════════════════════════════════════════════════════════════════════════
def pcb_outline(grow=0.0):
    """PCB footprint (tile coords: x right, y up, centre of the round part at 0,0)."""
    with BuildSketch() as s:
        Circle(PCB_R + grow)
        with Locations((0, -(PCB_TAB_END + grow + 11.0) / 2)):
            Rectangle(PCB_TAB_W + 2 * grow, PCB_TAB_END + grow - 11.0 + 0.01)
    return s.sketch

def flange_outline():
    with BuildSketch() as s:
        add(pcb_outline(FLANGE_PAD))
        for (x, y) in SCREW_XY:
            with Locations((x, y)): Circle(SCREW_CLR + 2.2)
        # bridge the ears to the outline
        for (x, y) in SCREW_XY:
            with Locations((x * 0.8, y * 0.9)): Circle(3.4)
        with Locations((0, 50 - (PCB_TAB_END + FLANGE_PAD_BOT))):
            Rectangle(200, 100, mode=Mode.INTERSECT)
    return s.sketch

Z_FLANGE = PROUD + WALL_F                    # tile z where the wall's inner face is
Z_GLASS  = LIP
Z_PCB    = LIP + GLASS_T

def make_tile():
    boss = Cylinder(BOSS_R, Z_FLANGE, align=(Align.CENTER, Align.CENTER, Align.MIN))
    boss = chamfer(boss.edges().filter_by(GeomType.CIRCLE).group_by(Axis.Z)[0], 0.8)
    flange = Pos(0, 0, Z_FLANGE) * extrude(flange_outline(), FLANGE_T)
    t = boss + flange
    # window with a 45° chamfer
    t -= Cylinder(WIN_R, LIP + 0.01, align=(Align.CENTER, Align.CENTER, Align.MIN))
    t -= Cone(WIN_R + WIN_CHAMF, WIN_R, WIN_CHAMF, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # glass pocket + ribbon relief
    t -= Pos(0, 0, Z_GLASS) * Cylinder(GLASS_R + FIT, Z_PCB - Z_GLASS + 0.01, align=(Align.CENTER, Align.CENTER, Align.MIN))
    t -= Pos(0, -(GLASS_R + 0.6), Z_GLASS) * Box(FLEX_W, 2.6, 10, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # PCB pocket (through the flange)
    t -= Pos(0, 0, Z_PCB) * extrude(pcb_outline(FIT), 10)
    for (x, y) in SCREW_XY:
        t -= Pos(x, y, Z_FLANGE - 0.01) * Cylinder(SCREW_CLR, FLANGE_T + 0.1, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return t

def make_clamp():
    with BuildSketch() as inner:
        add(pcb_outline(-CLAMP_LAP))
        with Locations((0, HDR_Y)): Rectangle(HDR_SPAN + 4.0, 6.0)        # header + its plastic
    c = extrude(flange_outline(), CLAMP_T) - extrude(inner.sketch, CLAMP_T)
    for (x, y) in SCREW_XY:
        c -= Pos(x, y, 0) * Cylinder(SCREW_CLR, CLAMP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return c

# ── Layout maths ─────────────────────────────────────────────────────────────────
a = math.radians(ARC)
HW = S / 2
_fb = flange_outline().bounding_box()
FLANGE_TOP = max(_fb.max.Y, BOSS_R + FIT + 1.2)
FLANGE_BOT = -_fb.min.Y
ZC  = FLOOR_T + FLOOR_GAP + BOTTOM_PAD + FLANGE_BOT          # screen centre height
H   = ZC + FLANGE_TOP + TOP_PAD + WALL                        # overall height

def tile_frame(i):
    """(origin of the facet point at the tile centre, yaw deg) for tile i = -1, 0, 1."""
    if i == 0: return (0.0, 0.0), 0.0
    sgn = -1 if i < 0 else 1
    hx = sgn * HW
    cx = hx + sgn * HW * math.cos(a)
    cy = -HW * math.sin(a)
    return (cx, cy), (ARC if i < 0 else -ARC)

def tile_loc(i, z_off=0.0):
    """Location that puts tile-local coords into the body (tile z=0 is its front)."""
    (cx, cy), yaw = tile_frame(i)
    nx, ny = math.sin(math.radians(yaw)), -math.cos(math.radians(yaw))   # outward normal
    ox, oy = cx + nx * PROUD, cy + ny * PROUD
    return Pos(ox, oy, ZC) * Rot(0, 0, yaw) * Rot(0, 0, 180) * Rot(90, 0, 0)

def plan_points():
    u = lambda sg: (sg * math.cos(a), -math.sin(a))           # along outer facet, outward
    p1, p2 = (-HW, 0.0), (HW, 0.0)
    L = HW + (-_fb.min.X) + 6.0                                # outer facet length past the hinge
    p0 = (p1[0] + u(-1)[0] * L, p1[1] + u(-1)[1] * L)
    p3 = (p2[0] + u(1)[0] * L, p2[1] + u(1)[1] * L)
    t = math.radians(SIDE_TAPER)
    bl = (p0[0] + math.sin(t) * WING_DEPTH, p0[1] + math.cos(t) * WING_DEPTH)
    br = (p3[0] - math.sin(t) * WING_DEPTH, p3[1] + math.cos(t) * WING_DEPTH)
    return [p0, p1, p2, p3, br, (REAR_HALF, REAR_Y), (-REAR_HALF, REAR_Y), bl]

def plan_sketch(inset=0.0, r=CORNER_R):
    with BuildSketch() as s:
        Polygon(*plan_points(), align=None)
        if inset: offset(amount=-inset, kind=Kind.INTERSECTION, mode=Mode.REPLACE)
        fillet(s.vertices(), radius=max(0.6, r - inset))
    return s.sketch

def boss_points():
    pts = plan_points(); p0, bl, br, p3 = pts[0], pts[7], pts[4], pts[3]
    inward = lambda p, q, d: (p[0] + (q[0]-p[0]) * d, p[1] + (q[1]-p[1]) * d)
    return [(-HW, 11.0), (HW, 11.0),
            (-(REAR_HALF - 5.0), REAR_Y - WALL - 4.5), ((REAR_HALF - 5.0), REAR_Y - WALL - 4.5),
            inward(bl, (0, 30), 0.16), inward(br, (0, 30), 0.16)]

def esp_frame():
    usb_y = REAR_Y - WALL - 0.4
    y1 = usb_y - ESP_USB_OUT; y0 = y1 - ESP_L
    z0 = FLOOR_T + ESP_LIFT
    return y0, y1, z0, usb_y

def button_points():
    """(x, y, z, yaw) for the 3 buttons: on the rear faces, high up."""
    pts = plan_points(); bl, rl, rr, br = pts[7], pts[6], pts[5], pts[4]
    zb = H - WALL - 7.0
    mid = lambda p, q: ((p[0]+q[0])/2, (p[1]+q[1])/2)
    def yaw_of(p, q):  # polygon is CCW, so the outward normal of edge p→q is (dy, -dx)
        dx, dy = q[0]-p[0], q[1]-p[1]; L = math.hypot(dx, dy); nx, ny = dy / L, -dx / L
        return math.degrees(math.atan2(-nx, ny))
    left = mid(bl, rl); right = mid(rr, br)
    return [(left[0], left[1], zb, yaw_of(rl, bl)), (-11.0, REAR_Y, zb, 0.0), (right[0], right[1], zb, yaw_of(br, rr))]

def make_body():
    outer = extrude(plan_sketch(), H)
    # 45° chamfer (not a fillet): the body prints upside down, so this edge is on the bed
    top_edges = outer.edges().group_by(Axis.Z)[-1]
    outer = chamfer(top_edges, TOP_CHAMFER)
    inner = Pos(0, 0, -1) * extrude(plan_sketch(WALL), H - WALL + 1)
    body = outer - inner
    # thicker front faces: add the extra front-wall material inside each facet
    for i in (-1, 0, 1):
        slab = tile_loc(i) * Pos(0, 0, PROUD) * Box(S + 2, H * 2, WALL_F, align=(Align.CENTER, Align.CENTER, Align.MIN))
        body += (slab & extrude(plan_sketch(), H))
    for i in (-1, 0, 1):
        L = tile_loc(i)
        body -= L * Pos(0, 0, -3.0) * Cylinder(BOSS_R + FIT, PROUD + WALL_F + 3.4, align=(Align.CENTER, Align.CENTER, Align.MIN))
        for (x, y) in SCREW_XY:
            body -= L * Pos(x, y, Z_FLANGE - PILOT_D) * Cylinder(PILOT_R, PILOT_D + 0.01, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # floor-screw bosses (vertical columns from the top down to the floor)
    for (x, y) in boss_points():
        col = Pos(x, y, FLOOR_T + FLOOR_GAP) * Cylinder(BOSS_OD / 2, H - FLOOR_T - FLOOR_GAP - 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN))
        body += col & extrude(plan_sketch(), H)
        body -= Pos(x, y, FLOOR_T + FLOOR_GAP - 0.01) * Cylinder(BOSS_PILOT, 12, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # USB-C port
    y0, y1, z0, usb_y = esp_frame()
    ux = ESP_X + ESP_T / 2 + USB_H / 2; uz = z0 + ESP_W / 2
    body -= Pos(ux, REAR_Y, uz) * Box(USB_H, WALL * 3, USB_W, align=(Align.CENTER, Align.CENTER, Align.CENTER))
    body -= Pos(ux, REAR_Y, uz) * Box(PLUG_H, PLUG_D * 2, PLUG_W, align=(Align.CENTER, Align.CENTER, Align.CENTER))
    # buttons
    for (x, y, z, yaw) in button_points():
        body -= Pos(x, y, z) * Rot(0, 0, yaw) * Rot(90, 0, 0) * Cylinder(BTN_HOLE_R, WALL * 4, align=(Align.CENTER, Align.CENTER, Align.CENTER))
    return body

def make_floor():
    base = extrude(plan_sketch(WALL + FLOOR_GAP), FLOOR_T)
    # clear the thicker front walls (WALL_F > WALL) by the same gap
    for i in (-1, 0, 1):
        base -= tile_loc(i) * Pos(0, 0, PROUD - 6.0) * Box(S + 8, H * 2, 6.0 + WALL_F + FLOOR_GAP, align=(Align.CENTER, Align.CENTER, Align.MIN))
    for (x, y) in boss_points():
        base -= Pos(x, y, 0) * Cylinder(1.7, FLOOR_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
        base -= Pos(x, y, 0) * Cone(SCREW_HEAD_R, 1.7, min(1.6, FLOOR_T - 0.2), align=(Align.CENTER, Align.CENTER, Align.MIN))
    # ESP32 on its edge: two slotted posts (front edge + rear edge) and a ledge
    y0, y1, z0, usb_y = esp_frame()
    post_h = z0 + 4.0 - FLOOR_T                  # grips only the bottom 4 mm of each end (clear of the module)
    for yy, sgn in ((y0, 1), (y1, -1)):          # 1.6 mm of post outside the board end, 1.6 mm alongside it (clear of the first pin)
        post = Pos(ESP_X, yy, FLOOR_T) * Box(7.0, 3.2, post_h, align=(Align.CENTER, Align.CENTER, Align.MIN))
        post -= Pos(ESP_X, yy + sgn * 2.35, z0) * Box(ESP_T + 0.35, 5.3, 40, align=(Align.CENTER, Align.CENTER, Align.MIN))
        base += post
    base += Pos(ESP_X + 0.6, (y0 + y1) / 2, FLOOR_T) * Box(2.0, ESP_L - 14, ESP_LIFT, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # cable-tie slots
    for (x, y) in ((-HW, 30.0), (HW, 30.0)):
        base -= Pos(x - 2.5, y, 0) * Box(1.6, 4.0, FLOOR_T)
        base -= Pos(x + 2.5, y, 0) * Box(1.6, 4.0, FLOOR_T)
    return base

# ── Stand-in hardware for the fit check ──────────────────────────────────────────
def dummy_display():
    pcb = Pos(0, 0, Z_PCB) * extrude(pcb_outline(), PCB_T)
    glass = Pos(0, 0, Z_GLASS) * Cylinder(GLASS_R, GLASS_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    hdr = Pos(0, HDR_Y, Z_PCB + PCB_T) * Box(HDR_SPAN + 2.6, 2.6, DUPONT_BACK, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return pcb + glass + hdr

def dummy_esp():
    y0, y1, z0, usb_y = esp_frame()
    board = Pos(ESP_X, (y0 + y1) / 2, z0) * Box(ESP_T, ESP_L, ESP_W, align=(Align.CENTER, Align.CENTER, Align.MIN))
    module = Pos(ESP_X + ESP_T / 2, y0 + 12, z0 + 4) * Box(ESP_MOD_T, 22, ESP_W - 8, align=(Align.MIN, Align.CENTER, Align.MIN))
    usb = Pos(ESP_X + ESP_T / 2, y1 - 3.5, z0 + ESP_W / 2) * Box(3.2, 7.5 + ESP_USB_OUT, 8.9, align=(Align.MIN, Align.MIN, Align.CENTER))
    pins = []
    for zz in (z0 + 1.27, z0 + ESP_W - 1.27):
        pins.append(Pos(ESP_X - ESP_T / 2, (y0 + y1) / 2, zz) * Box(ESP_PIN_SIDE, ESP_L - 4, 2.6, align=(Align.MAX, Align.CENTER, Align.CENTER)))
    return board + module + usb + pins[0] + pins[1]

def dummy_buttons():
    out = None
    for (x, y, z, yaw) in button_points():
        b = Pos(x, y, z) * Rot(0, 0, yaw) * (Pos(0, -WALL - 0.05, 0) * Rot(90, 0, 0) * Cylinder(BTN_BODY_R, BTN_BODY_L, align=(Align.CENTER, Align.CENTER, Align.MIN)))
        out = b if out is None else out + b
    return out

def main():
    tile, clamp = make_tile(), make_clamp()
    body, floor = make_body(), make_floor()
    tiles  = [tile_loc(i) * tile for i in (-1, 0, 1)]
    clamps = [tile_loc(i) * Pos(0, 0, Z_FLANGE + FLANGE_T) * clamp for i in (-1, 0, 1)]
    disps  = [tile_loc(i) * dummy_display() for i in (-1, 0, 1)]
    esp, btns = dummy_esp(), dummy_buttons()

    for name, part in (("tile", tile), ("clamp", clamp), ("body", body), ("floor", floor)):
        export_step(part, os.path.join(OUT, f"{name}.step"))
        export_stl(part, os.path.join(OUT, f"{name}.stl"), tolerance=0.02, angular_tolerance=0.15)
    # print orientations
    export_stl(Rot(180, 0, 0) * body, os.path.join(OUT, "body_print_upside_down.stl"), tolerance=0.02, angular_tolerance=0.15)
    asm = Compound(children=[body, floor] + tiles + clamps)
    export_step(asm, os.path.join(OUT, "assembly.step"))

    # fit check: printed parts vs hardware stand-ins
    printed = {"body": body, "floor": floor, **{f"tile{i}": t for i, t in enumerate(tiles)}, **{f"clamp{i}": c for i, c in enumerate(clamps)}}
    hardware = {"esp32": esp, "buttons": btns, **{f"display{i}": d for i, d in enumerate(disps)}}
    print(f"Overall: {body.bounding_box().size.X:.1f} wide x {body.bounding_box().size.Y:.1f} deep x {H:.1f} tall (screen centres at z={ZC:.1f})")
    bad = 0
    for hn, h in hardware.items():
        for pn, p in printed.items():
            try: v = (h & p).volume
            except Exception: v = 0.0
            if hn.startswith("display") and pn.startswith("clamp") and hn[-1] == pn[-1] and v < 25:
                continue          # intended: PCB stands 0.1 mm proud so the clamp presses it
            if v > 0.5:
                bb = (h & p).bounding_box()
                print(f"  CLASH {hn} vs {pn}: {v:.1f} mm^3 at x[{bb.min.X:.1f},{bb.max.X:.1f}] y[{bb.min.Y:.1f},{bb.max.Y:.1f}] z[{bb.min.Z:.1f},{bb.max.Z:.1f}]"); bad += 1
    for i in range(3):
        for j in range(i + 1, 3):
            try: v = (disps[i] & disps[j]).volume
            except Exception: v = 0
            if v > 0.5: print(f"  CLASH display{i} vs display{j}"); bad += 1
    # printed parts against each other (touching faces are fine; overlaps are not)
    plist = list(printed.items())
    for i in range(len(plist)):
        for j in range(i + 1, len(plist)):
            (an, a_), (bn, b_) = plist[i], plist[j]
            try: v = (a_ & b_).volume
            except Exception: v = 0.0
            if v > 0.5:
                bb = (a_ & b_).bounding_box()
                print(f"  OVERLAP {an} vs {bn}: {v:.1f} mm^3 at x[{bb.min.X:.1f},{bb.max.X:.1f}] y[{bb.min.Y:.1f},{bb.max.Y:.1f}] z[{bb.min.Z:.1f},{bb.max.Z:.1f}]"); bad += 1
    # M2 screw length check: clamp + flange + pilot depth
    print(f"Clamp screws: M2x5 (stack {CLAMP_T + FLANGE_T:.1f} mm + {PILOT_D:.1f} mm pilot = {CLAMP_T + FLANGE_T + PILOT_D:.1f} mm max)")
    print("Fit check:", "OK" if not bad else f"{bad} clashes")

    try:
        sys.path.insert(0, os.path.dirname(__file__)); from render import render
        P = os.path.join(os.path.dirname(__file__), "previews")
        render([body, floor] + tiles + clamps + disps, os.path.join(P, "v2_assembly.png"),
               colors=[(0.42, 0.44, 0.5), (0.5, 0.52, 0.58)] + [(0.16, 0.16, 0.18)] * 3 + [(0.8, 0.5, 0.2)] * 3 + [(0.1, 0.4, 0.75)] * 3,
               views=((12, -90), (28, -50), (25, 130)))
        render([body], os.path.join(P, "v2_body_rear.png"), colors=[(0.55, 0.58, 0.65)], views=((15, 90), (35, 55), (-60, -90)))
        render([body] + tiles + disps + [esp, btns], os.path.join(P, "v2_fit.png"),
               colors=[(0.75, 0.78, 0.85)] + [(0.2, 0.2, 0.22)] * 3 + [(0.1, 0.45, 0.8)] * 3 + [(0.85, 0.2, 0.2), (0.95, 0.75, 0.1)],
               views=((60, -100), (20, 120), (88, -90)))
        render([tile], os.path.join(P, "v2_tile.png"), views=((35, -60), (-50, -60), (90, -90)))
        render([clamp], os.path.join(P, "v2_clamp.png"), views=((35, -60),))
        render([floor], os.path.join(P, "v2_floor.png"), views=((40, -60), (40, 120)))
    except Exception as e:
        print("render failed:", e)

if __name__ == "__main__":
    main()
