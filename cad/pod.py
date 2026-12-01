"""
CarCoach display pod — generated from pod_settings.toml (+ optional preset files on top).

    cd ~/Desktop/CarCoach/cad
    ./.venv/bin/python pod.py                               # pod_settings.toml → out/pod_*
    ./.venv/bin/python pod.py presets/curved_bottom.toml    # settings + preset  → out/pod-curved_bottom_*
    ./.venv/bin/python pod.py --window-styles               # also draw previews/window_styles.png

Writes, for each part (body, plate, clamp0-2 when mount = "clamp"):
    out/<name>_<part>.step        import into Onshape (Insert → Import) to view, measure or tweak
    out/<name>_<part>.stl         as designed
    out/<name>_<part>_print.stl   already turned to its print orientation — just slice it
plus out/<name>_assembly.step, out/<name>_report.txt and previews/<name>_*.png.

Frame: x = right, y = toward the back, z = up. Front face y = 0, bottom z = 0.
"""
import math, os, sys, tomllib
from build123d import *

HERE = os.path.dirname(os.path.abspath(__file__))
OUT, PREV = os.path.join(HERE, "out"), os.path.join(HERE, "previews")
os.makedirs(OUT, exist_ok=True); os.makedirs(PREV, exist_ok=True)

# ── settings ──────────────────────────────────────────────────────────────────────────
def merge(a, b):
    for k, v in b.items():
        if isinstance(v, dict) and isinstance(a.get(k), dict): merge(a[k], v)
        else: a[k] = v
    return a

ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
FLAGS = {a for a in sys.argv[1:] if a.startswith("--")}
with open(os.path.join(HERE, "pod_settings.toml"), "rb") as f: CFG = tomllib.load(f)
for p in ARGS:
    with open(p if os.path.isabs(p) else os.path.join(HERE, p), "rb") as f: merge(CFG, tomllib.load(f))
NAME = "pod" + ("-" + "+".join(os.path.splitext(os.path.basename(p))[0] for p in ARGS) if ARGS else "")
# output folders: out/ for your settings, out/presets/<name>/ for a preset run (same layout), previews alike
PRESET = "+".join(os.path.splitext(os.path.basename(p))[0] for p in ARGS)
BASE = os.path.join(OUT, "presets", PRESET) if ARGS else OUT
PREV_D = os.path.join(PREV, "presets", PRESET) if ARGS else PREV
D_PRINT, D_TEST, D_CAD = (os.path.join(BASE, d) for d in ("print", "test_pieces", "onshape"))
FILE_NAME = {"plate": "back_cover"}                       # file names people see
SH, WL, BT, DS, ES, US, PL, BU, EX = (CFG[k] for k in ("shape", "walls", "bottom", "displays", "esp32", "usb", "plate", "buttons", "extras"))
REPORT = []
def note(msg=""): REPORT.append(msg); print(msg)

# ── hardware dimensions ──────────────────────────────────────────────────────────────────
# Hosyond 1.28" GC9A01 round module (seller drawing)
PCB_R, TAB_W, TAB_END, PCB_T = 19.0, 22.92, 26.5, 1.6       # tab end = 26.5 from the centre
GLASS_R, GLASS_T = 17.8, DS["glass_thickness"]
TAB_HOLES = [(-9.63, -(TAB_END - 5.83)), (9.63, -(TAB_END - 5.83))]
HDR_Y, HDR_SPAN = -(TAB_END - 1.76), 15.24
# screws / inserts
M2_PILOT, M2_CLEAR, M2_INSERT_D, M2_INSERT_L = 1.6, 2.3, 3.2, 3.0
M3_PILOT = 2.6
# ESP32 dev board (38-pin NodeMCU style), mounted module side DOWN so the pins point up
MOD_L, MOD_W, MOD_T = 25.5, 18.0, 3.2           # WROOM-32 module with shield
USB_RX = (7.35, 8.94, 3.26)                      # USB-C receptacle (along the board, across, thick)
PLUG = (20.0, 12.5, 7.0)                         # USB-C plug overmold (length, width, thickness)
ROW_PITCH = 2.54
CLIP_GAP, CLIP_T, CLIP_W, CLIP_IN = 0.15, 1.4, 4.0, 3.0   # snap finger: gap to board, thickness, width, inset from the long edge
                                                          #  (3.0 keeps the hook clear of the black header strips)
HOOK_OVER, HOOK_T = CFG["esp32"]["hook_overlap"], 1.0   # how far the hooks reach over the board, hook thickness
END_LEDGE = CFG["esp32"].get("end_ledge", 1.0)          # how far the corner ledges reach in under the board ends
STUB, PAD_R = 1.6, 0.9                                   # header pin stubs + solder under the board (module side), pad radius
GUIDE_GAP, GUIDE_T, GUIDE_L, GUIDE_UP = 0.25, 1.6, 5.0, 0.8   # corner side guides: gap to the board, thickness, length, height above the PCB
WALL_GAP = CLIP_GAP + CLIP_T + HOOK_OVER + 0.4           # board end to the side wall: room for that end's hooks to flex

W, H, D = SH["width"], SH["height"], SH["depth"]
TD, RWH = SH["top_depth"], SH["rear_wall_height"]
TF, TS, TT, TR, TB, RIM_T = WL["front"], WL["side"], WL["top"], WL["rear"], WL["floor"], WL["back_frame"]
FIT = DS["pocket_fit"]
POCKET_D = GLASS_T + PCB_T + 0.1
USE_LIP = DS["far_edge_lip"] and DS["mount"] == "tab_screws"
SNAP = DS["mount"] == "snap"
SNAP_OVER = DS.get("snap_overlap", 0.7)       # snap: how far the hooks reach over the PCB
SNAP_TAB_T, SNAP_TOP_T = 1.0, 1.5             # snap: tab-side post thickness (bends sideways), top arm thickness (bends up)
SNAP_TAB_OVER = min(SNAP_OVER, 0.6)           # the short tab posts reach less, so they bend less (ASA is less forgiving than PETG)
FLUSH = PL["style"] == "flush"                  # the plate is the back 3 mm of one continuous wedge
INSET = PL["style"] == "inset"                  # the plate drops into a recess, framed by the body (like the robot head)
WEDGE = FLUSH or INSET                          # outer shape includes the plate's thickness
WRAP = INSET and PL["wrap_rear"]                # the inset cover also wraps down over the lower back wall
LIP_OVER = DS["lip_overlap"]
SLACK = LIP_OVER + 0.3 if USE_LIP else 0.0      # room to slide each screen toward its tab while fitting it
CENTERS = [(-DS["spacing"], DS["center_height"]), (0.0, DS["center_height"]), (DS["spacing"], DS["center_height"])]

C, MN, MX = Align.CENTER, Align.MIN, Align.MAX
def cyl(r, h): return Cylinder(r, h, align=(C, C, MN))
def box(x0, x1, y0, y1, z0, z1):
    x0, x1 = sorted((x0, x1)); y0, y1 = sorted((y0, y1)); z0, z1 = sorted((z0, z1))
    return Pos(x0, y0, z0) * Box(x1 - x0, y1 - y0, z1 - z0, align=(MN, MN, MN))
def prism_xz(pts, y0, y1):
    """Prism with an (x, z) polygon cross-section, from y0 to y1."""
    y0, y1 = sorted((y0, y1))
    with BuildSketch(Plane.XZ) as s: Polygon(*pts, align=None)
    return Pos(0, y1, 0) * extrude(s.sketch, y1 - y0)             # Plane.XZ extrudes toward -y
def fuse(parts):
    parts = [p for p in parts if p is not None]
    if not parts: return None
    out = parts[0]
    for p in parts[1:]: out += p
    return out

# ── slope ───────────────────────────────────────────────────────────────────────────────
A = Vector(0, TD, H)                             # top edge of the back slope
B = Vector(0, D, RWH)                            # bottom edge
UP_SLOPE = (A - B).normalized()
N = Vector(0, H - RWH, D - TD).normalized()      # outward normal of the back
SLOPE_ANGLE = math.degrees(math.atan2(H - RWH, D - TD))   # from horizontal
def on_slope(u, v): return B + Vector(u, 0, 0) + UP_SLOPE * v    # u = x, v = mm up the slope from its bottom edge
def slope_loc(p): return Plane(origin=p, x_dir=(1, 0, 0), z_dir=N).location

def disp_loc(cx, cz):
    """Display frame: x right, y toward the far edge (away from the tab), z toward the FRONT; z = 0 at the front wall's inner face."""
    loc = Pos(cx, TF, cz) * Rot(90, 0, 0)
    return loc * Rot(0, 0, 180) if DS["tab"] == "up" else loc

def pcb_outline(grow=0.0, tab_extra=0.0):
    with BuildSketch() as s:
        Circle(PCB_R + grow)
        top, bot = -11.0, -(TAB_END + grow + tab_extra)
        with Locations((0, (top + bot) / 2)): Rectangle(TAB_W + 2 * grow, top - bot)
    return s.sketch

def xz_rrect(w, z0, z1, r):
    """Rounded rectangle on a vertical (x, z) plane, x centred, z from z0 to z1 — Plane.XZ extrudes toward -y."""
    with BuildSketch(Plane.XZ) as s:
        with Locations((0, (z0 + z1) / 2)): RectangleRounded(w, z1 - z0, min(r, w / 2 - 0.01, (z1 - z0) / 2 - 0.01))
    return s.sketch

def rear_loc(x, z):
    """Frame on the inner face of the lower back strip: +Z points out the back."""
    return Plane(origin=(x, D - TR, z), x_dir=(1, 0, 0), z_dir=(0, 1, 0)).location

def rrect(w, h, r):
    with BuildSketch() as s: RectangleRounded(w, h, min(r, w / 2 - 0.01, h / 2 - 0.01))
    return s.sketch

def obround(r, slack):
    with BuildSketch() as s:
        Circle(r)
        if slack > 0:
            with Locations((0, -slack)): Circle(r)
            with Locations((0, -slack / 2)): Rectangle(2 * r, slack)
    return s.sketch

# ── outer shell ─────────────────────────────────────────────────────────────────────────
def sagitta():
    R = BT["curve_radius"]
    if R <= 0: return 0.0
    span = W if BT["curve_axis"] == "side_to_side" else D
    return R - math.sqrt(R * R - (span / 2) ** 2)

def sharp_edges(sol, deg=12.0):
    """Edges where the two faces meet at a real angle (skips the smooth seams of existing roundings)."""
    out = []
    for e in sol.edges():
        fs = [f for f in sol.faces() if any(e.is_same(k) for k in f.edges())]
        if len(fs) != 2: continue
        p = e.position_at(0.5)
        try:
            if fs[0].normal_at(p).get_angle(fs[1].normal_at(p)) > deg: out.append(e)
        except Exception:
            out.append(e)
    return out

def top_corner():
    """Where the top-to-side rounding meets the back: centre (u, v) of the elliptical corner on the seat plane, or None."""
    rt = SH["top_radius"]
    if rt <= SH["edge_radius"]: return None
    t = PL["thickness"] if WEDGE else 0.0
    zc = H - rt
    y = D + (t - (zc - RWH) * N.Z) / N.Y
    return W / 2 - rt, (Vector(0, y, zc) - B).dot(UP_SLOPE), rt, rt / UP_SLOPE.Z     # ue, ve, a, b (face corner)

def outline_sketch(pu, v0, v1, r0, v_ref, grow=0.0, n=24):
    """Plate/recess outline on the seat plane, in slope_loc(on_slope(0, v_ref)) coordinates (local y = v_ref - v).
    Top corners follow the top-to-side rounding (elliptical) when there is one, else radius r0."""
    pu, v0, v1, r0 = pu + grow, v0 - grow, v1 + grow, r0 + grow
    tc = top_corner()
    pts = []
    def arc(cu, cv, a, b, a0, a1):
        for k in range(n + 1):
            th = math.radians(a0 + (a1 - a0) * k / n); pts.append((cu + a * math.cos(th), cv + b * math.sin(th)))
    arc(-pu + r0, v0 + r0, r0, r0, 180, 270)
    arc(pu - r0, v0 + r0, r0, r0, 270, 360)
    if tc:
        ue = tc[0]; ve = tc[1]; a = pu - ue; b = v1 - ve
        arc(ue, ve, a, b, 0, 90); arc(-ue, ve, a, b, 90, 180)
    else:
        arc(pu - r0, v1 - r0, r0, r0, 0, 90); arc(-pu + r0, v1 - r0, r0, r0, 90, 180)
    with BuildSketch() as s: Polygon(*[(u, v_ref - v) for (u, v) in pts], align=None)
    return s.sketch

def slope_face(o):
    faces = [f for f in o.faces() if f.geom_type == GeomType.PLANE and f.normal_at().dot(N) > 0.999]
    return max(faces, key=lambda f: f.area) if faces else None

def outer_solid():
    """The whole outside. Flush plate: the wedge's back face is the plate's outside, so the plate's
    edges carry straight on from the top, the rear strip and the sides."""
    s = sagitta()
    t = PL["thickness"] if WEDGE else 0.0
    ay = D + (t - (H - RWH) * N.Z) / N.Y         # outer back plane meets the top here (= top_depth when t = 0)
    bz = RWH + t / N.Z                             # ... and the rear face here
    with BuildSketch(Plane.YZ) as prof:
        Polygon((0, -s), (0, H), (ay, H), (D, bz), (D, -s), align=None)
    o = Pos(-W / 2, 0, 0) * extrude(prof.sketch, W)
    r, rt = SH["edge_radius"], SH["top_radius"]
    if rt > r:                                      # the top flows into the sides
        top_side = [e for e in o.edges() if abs(e.center().Z - H) < 1e-6 and abs(abs(e.center().X) - W / 2) < 1e-6]
        try: o = fillet(top_side, rt)
        except Exception as ex: note(f"  NOTE: top rounding failed ({type(ex).__name__}) — try a smaller top_radius")
    if r > 0:
        edges = sharp_edges(o)
        if WEDGE or SH["back_edges"] == "sharp":
            back = slope_face(o).edges()
            edges = [e for e in edges if not any(e.is_same(k) for k in back)]
        try:
            o = fillet(edges, r) if SH["edge_style"] == "round" else chamfer(edges, r * 0.7)
        except Exception as ex:
            note(f"  NOTE: edge rounding failed ({type(ex).__name__}) — try a smaller edge_radius")
    rb = PL["back_edge_radius"]
    if WEDGE and rb > 0:                            # round the back edges too
        try:
            bf = slope_face(o)
            o = fillet(bf.edges(), rb) if SH["edge_style"] == "round" else chamfer(bf.edges(), rb * 0.8)
        except Exception as ex:
            note(f"  NOTE: back edge rounding failed ({type(ex).__name__}) — try a smaller plate.back_edge_radius")
    if s > 0:
        R = BT["curve_radius"]
        if BT["curve_axis"] == "side_to_side":
            o -= Pos(0, D / 2, -R) * Rot(90, 0, 0) * Cylinder(R, D * 3)
        else:
            o -= Pos(0, D / 2, -R) * Rot(0, 90, 0) * Cylinder(R, W * 3)
    return o

def face_uv_bounds(f):
    us, vs = [], []
    pts = [Vector(v.X, v.Y, v.Z) for v in f.vertices()] + [e.position_at(t) for e in f.edges() for t in (0.25, 0.5, 0.75)]
    for p in pts: us.append(p.X); vs.append((p - B).dot(UP_SLOPE))
    return min(us), max(us), min(vs), max(vs)

# ── display holder ──────────────────────────────────────────────────────────────────────
CLAMP_SCREWS = [(-16.0, 16.0), (16.0, 16.0), (-15.0, -21.5), (15.0, -21.5)]

def holder_and_lips():
    hold = Pos(0, TF, TB) * Box(W - 2 * TS, POCKET_D, H - TB - TT, align=(C, MN, MN))
    lips = []
    for (cx, cz) in CENTERS:
        L = disp_loc(cx, cz)
        # round part: glass + PCB depth; tab: PCB depth only, so the tab sits on solid material under its screws
        hold -= L * (Pos(0, 0, -POCKET_D - 0.01) * extrude(obround(PCB_R + FIT, SLACK), POCKET_D + 0.02))
        hold -= L * (Pos(0, 0, -POCKET_D - 0.01) * extrude(pcb_outline(FIT, SLACK), PCB_T + 0.11))
        # flex-cable relief where the glass's ribbon folds round to the back
        hold -= L * (Pos(0, -(GLASS_R + 0.3 + PCB_R + 0.6) / 2 - SLACK / 2, -POCKET_D / 2) * Box(18.0, (PCB_R + 0.6) - (GLASS_R + 0.3) + SLACK, POCKET_D + 0.02))
        if USE_LIP:
            y0, y1 = PCB_R - LIP_OVER, PCB_R + FIT + 1.5
            lips.append(L * (Pos(0, (y0 + y1) / 2, -POCKET_D - 0.6) * Box(14.0, y1 - y0, 1.2)))
        if DS["mount"] == "tab_screws":
            for (hx, hy) in TAB_HOLES:
                if DS["tab_screw"] == "insert":
                    hold -= L * (Pos(hx, hy, -GLASS_T - 0.01) * cyl(M2_INSERT_D / 2, M2_INSERT_L + 0.21))
                else:
                    hold -= L * (Pos(hx, hy, -GLASS_T - 0.01) * cyl(M2_PILOT / 2, 3.41))
        if DS["mount"] == "clamp":
            for (sx, sy) in CLAMP_SCREWS:
                hold -= L * (Pos(sx, sy, -POCKET_D - 0.01) * cyl(M2_PILOT / 2, 2.6))
    return hold, fuse(lips)

def make_clamp():
    with BuildSketch() as o:
        add(pcb_outline(1.8))
        for (x, y) in CLAMP_SCREWS:
            with Locations((x, y)): Circle(M2_CLEAR / 2 + 1.9)
        with Locations((0, 0)): Rectangle(DS["spacing"] - 1.6, 200, mode=Mode.INTERSECT)
    with BuildSketch() as i:
        add(pcb_outline(-1.0))
        with Locations((0, HDR_Y)): Rectangle(HDR_SPAN + 4.0, 6.0)
    c = extrude(o.sketch, 1.6) - extrude(i.sketch, 1.6)
    for (x, y) in CLAMP_SCREWS: c -= Pos(x, y, 0) * cyl(M2_CLEAR / 2, 1.6)
    return c

def windows(style=None, t=None):
    """Window through a wall of thickness t (display frame: front face at z = t). Returns (cut, added)."""
    t = TF if t is None else t
    style = style or DS["window_edge"]
    rw, e = DS["window_d"] / 2, DS["window_edge_size"]
    cut = Pos(0, 0, -0.2) * cyl(rw, t + 0.4)
    add_ = None
    if style == "chamfer":
        e = min(e, t - 0.4)
        cut += Pos(0, 0, t - e) * Cone(rw, rw + e + 0.01, e + 0.01, align=(C, C, MN))
    elif style == "fillet":
        e = min(e, t - 0.4)
        with BuildSketch(Plane.XZ) as prof:          # (radius, z) profile, revolved about the window axis
            with BuildLine():
                Polyline((rw + e, t), (rw + e, t + 0.3), (rw - 0.01, t + 0.3), (rw - 0.01, t - e))
                RadiusArc((rw - 0.01, t - e), (rw + e, t), e)
            make_face()
        cut += revolve(prof.sketch, Axis.Z)
    elif style == "inset":
        cut += Pos(0, 0, t - 1.0) * cyl(rw + e, 1.2)                             # 1 mm deep round step, e wide
    elif style == "bezel":
        bh = DS["bezel_height"]
        ring = Pos(0, 0, t - 0.01) * cyl(rw + e, bh + 0.01)
        ring = chamfer(ring.edges().filter_by(GeomType.CIRCLE).sort_by(Axis.Z)[-1:], min(0.8, bh * 0.6))
        ring -= Pos(0, 0, -1) * cyl(rw, t + bh + 2)
        ring -= Pos(0, 0, t + bh - 0.8) * Cone(rw, rw + 0.8, 0.81, align=(C, C, MN))
        add_ = ring
    return cut, add_

def prism_xy(pts, z0, z1):
    """Prism with an (x, y) polygon cross-section, from z0 to z1."""
    with BuildSketch(Plane.XY) as s: Polygon(*pts, align=None)
    return Pos(0, 0, min(z0, z1)) * extrude(s.sketch, abs(z1 - z0))

def screen_snaps():
    """mount = "snap": per screen, 2 posts out of the floor whose hooks grip the sides of the tab, and a springy arm out of
    the top wall whose hook grips the top edge. Push the screen straight in until it clicks (made to go in once).
    Returns (added, relief): relief is cut from the holder plate first so the hooks don't fuse to it when printed."""
    YB, YP = TF + GLASS_T + PCB_T, TF + POCKET_D           # PCB back face, holder plate back face
    add, cut = [], []
    for (cx, cz) in CENTERS:
        zh = cz - (TAB_END - 5.83)                          # tab-hole height: hooks sit just below it
        z0h, z1h = zh - 1.3, zh + 0.3
        for sx in (-1, 1):
            ex = cx + sx * TAB_W / 2                        # tab side edge
            pin, pout = ex + sx * (FIT + 0.2), ex + sx * (FIT + 0.2 + SNAP_TAB_T)
            add.append(box(pin, pout, YP + 0.35, YP + 3.35, TB - 0.01, z1h))
            tip = ex - sx * SNAP_TAB_OVER
            add.append(prism_xy([(tip, YB + 0.1), (pout, YB + 0.1), (pout, YB + 1.9), (pin, YB + 1.9), (tip, YB + 0.5)], z0h, z1h))
            cut.append(box(ex + sx * FIT, pout + sx * 0.6, YP - 0.7, YP + 0.01, z0h - 0.4, z1h + 0.4))
        zp = cz + PCB_R                                     # top edge of the PCB
        zb = zp + FIT + 0.4                                 # underside of the top arm
        arm = [(YB + 0.1, zp - SNAP_OVER), (YB + 0.5, zp - SNAP_OVER), (YB + 2.0, zb), (YP + 16, zb),
               (YP + 16, zb + SNAP_TOP_T), (YB + 0.1, zb + SNAP_TOP_T)]
        add.append(Pos(cx - 2.5, 0, 0) * prism_yz(arm, 0, 5.0))   # runs back into the sloped wall, which holds it
        cut.append(box(cx - 3.1, cx + 3.1, YP - 0.7, YP + 0.01, zp + FIT - 0.01, zb + SNAP_TOP_T + 0.6))
    return fuse(add), fuse(cut)

# ── ESP32 ───────────────────────────────────────────────────────────────────────────────
def esp_layout(side=None, usb_end=None):
    if ES["placement"] == "none": return None
    L, Wd, ov = ES["length"], ES["width"], ES["usb_overhang"]
    usb_end = usb_end or ES["usb_end"]
    sgn = 1 if usb_end == "right" else -1
    z0 = TB + ES["shelf_height"]
    y0 = TF + POCKET_D + (1.0 if DS["mount"] == "clamp" else 0.0) + 1.5; y1 = y0 + Wd   # right behind the screens (and clamps)
    side = usb_end if US["type"] == "direct" else (side or ES["side"])
    wall_end = 0
    if side in ("right", "left"):                            # push the board against that side wall
        wall_end = 1 if side == "right" else -1
        gap = (0.3 + ov) if US["type"] == "direct" else WALL_GAP   # direct: its port pokes into the wall (no hooks at that end)
        xc = wall_end * (W / 2 - TS - gap - L / 2)
    else:
        xc = ES["x"]
    x0, x1 = xc - L / 2, xc + L / 2
    end = x1 if sgn > 0 else x0
    usb = Vector(end + sgn * (ov - USB_RX[0] / 2), (y0 + y1) / 2, z0 - USB_RX[2] / 2)
    return dict(x0=x0, x1=x1, y0=y0, y1=y1, z0=z0, xc=xc, yc=(y0 + y1) / 2, sgn=sgn, end=end, usb=usb, wall_end=wall_end)

def esp_alt():
    """Mirror-image holder on the other side wall, so the board can go either way round."""
    if ES["placement"] == "none" or not ES["both_sides"] or US["type"] == "direct" or ES["side"] not in ("left", "right"):
        return None
    flip = {"left": "right", "right": "left"}
    return esp_layout(flip[ES["side"]], flip[ES["usb_end"]])

def prism_yz(pts, x0, x1):
    """Prism with a (y, z) polygon cross-section, from x0 to x1."""
    x0, x1 = sorted((x0, x1))
    with BuildSketch(Plane.YZ) as s: Polygon(*pts, align=None)
    return Pos(x0, 0, 0) * extrude(s.sketch, x1 - x0)

def esp_holder(e):
    """A seat the board drops straight into: 4 corner cradles (a ledge under each corner + a side guide), a pillar
    under the module, and 2 snap hooks at each end. Nothing to tuck under — press it down until it clicks."""
    if not ES["holder"] or e is None: return None
    z0, parts = e["z0"], []
    ztop, zb = z0 + PCB_T + 0.2 + HOOK_T, z0 + PCB_T + 0.2
    zg = z0 + PCB_T + GUIDE_UP                                        # top of the side guides
    for (ex, sx) in ((e["x0"], -1), (e["x1"], 1)):            # sx: outward along x at this end
        for (ey, sy) in ((e["y0"], -1), (e["y1"], 1)):        # sy: outward along y at this edge
            # ledge: only the very corner — the first header pins' solder stubs poke down ~1.3 mm in from each end
            parts.append(box(ex - sx * END_LEDGE, ex + sx * 0.6, ey - sy * 2.2, ey + sy * 0.25, TB, z0))
            # side guide along the long edge, with a lead-in so the board finds its place
            yi, yo = ey + sy * GUIDE_GAP, ey + sy * (GUIDE_GAP + GUIDE_T)
            parts.append(prism_yz([(yi, TB), (yo, TB), (yo, zg), (yi + sy * 0.6, zg), (yi, zg - 0.6)],
                                  ex - sx * GUIDE_L, ex + sx * 0.6))
            if sx == e["sgn"] and US["type"] == "direct": continue   # the side wall + port hold this end
            fx0, fx1 = ex + sx * CLIP_GAP, ex + sx * (CLIP_GAP + CLIP_T)
            fy0, fy1 = ey - sy * (CLIP_IN + CLIP_W), ey - sy * CLIP_IN
            parts.append(box(fx0, fx1, fy0, fy1, TB, ztop))
            parts.append(prism_xz([(fx0, zb), (ex - sx * HOOK_OVER, zb), (fx0, ztop)], fy0, fy1))
    if ES.get("module_support", False):                         # pillar under the module's metal shield (stops it sagging when pressed)
        far, sg = (e["x0"], 1) if e["sgn"] > 0 else (e["x1"], -1)
        parts.append(box(far + sg * 8.5, far + sg * 13.0, e["yc"] - 6, e["yc"] + 6, TB, z0 - MOD_T - 0.15))
    return fuse(parts)

# ── build everything ────────────────────────────────────────────────────────────────────
def usb_spot(e):
    """(kind, centre on the outside surface, outward normal) of the USB-C hole, or None."""
    t = US["type"]
    if t == "none": return None
    if t == "direct":
        if e is None: return None
        return ("side", Vector(e["sgn"] * W / 2, e["usb"].Y, e["usb"].Z), Vector(e["sgn"], 0, 0))
    if US["location"] == "plate": return ("plate", None, N)
    return ("rear", Vector(US["x"], D, US["z"]), Vector(0, 1, 0))

def build():
    o = outer_solid()
    below = slope_loc(on_slope(0, 0)) * Box(1000, 1000, 1000, align=(C, C, MX))     # inside of the plate's seat plane
    lower = o & below if FLUSH else o
    sf = slope_face(o & below if INSET else lower)
    if sf is None: raise SystemExit("could not find the flat back slope — check top_depth / rear_wall_height / edge_radius")
    bnd = u0, u1, v0, v1 = face_uv_bounds(sf)
    rim = PL["rim"]
    ou0, ou1, ov0, ov1 = u0 + PL["rim_sides"], u1 - PL["rim_sides"], v0 + rim, v1 - rim
    plate_rect = None
    if INSET:
        # visible back face spans v_lo..v_hi (seat-plane coordinates); leave the edge rounding + a flat border round the plate
        t, g, rb, bd = PL["thickness"], PL["gap"], PL["back_edge_radius"], PL["border"]
        v_lo = t * UP_SLOPE.Z / N.Z
        v_hi = (Vector(0, D + (t - (H - RWH) * N.Z) / N.Y, H) - B).dot(UP_SLOPE)
        ft, fb = rb * math.tan(math.acos(N.Z) / 2), rb * math.tan(math.acos(N.Y) / 2)
        pu = W / 2 - rb - bd - g
        pv0, pv1 = v_lo + fb + bd + g, v_hi - ft - bd - g
        plate_rect = (pu, pv0, pv1)
        ou0, ou1, ov0, ov1 = -pu + PL["seat_sides"], pu - PL["seat_sides"], pv0 + PL["seat"], pv1 - PL["seat"]
        btn_ref = (ov0, ov1)
        Lp = slope_loc(on_slope(0, (pv0 + pv1) / 2))
        if WRAP:
            # an L-shaped recess: the sloped back down to the bend, then on down the lower back wall to a short border
            zsb, vb = PL["rear_border"], -15.0
            Lw = slope_loc(on_slope(0, 0))
            lower = o - Lw * extrude(outline_sketch(pu, vb, pv1, 0.5, 0.0, g), t + 3)
            ztop = RWH + 20
            lower -= Pos(0, D + 1, 0) * extrude(xz_rrect(2 * pu + 2 * g, zsb - g, ztop, PL["corner_r"] + g), TR + 1)
            ov0 = -8.0                                   # the opening runs right down to the bend
            plate_rect = (pu, pv0, pv1)
        else:
            lower = o - slope_loc(on_slope(0, 0)) * extrude(outline_sketch(pu, pv0, pv1, PL["corner_r"], 0.0, g), t + 3)   # the recess
    if FLUSH and PL["seam"] > 0:                    # small V-groove where body and plate meet
        try: lower = chamfer(slope_face(lower).outer_wire().edges(), PL["seam"])
        except Exception as ex: note(f"  NOTE: seam chamfer on the body failed ({type(ex).__name__})")

    cav = Pos(0, TF, TB) * Box(W - 2 * TS, D - TF - TR, H - TB - TT, align=(C, MN, MN))
    if SH["top_radius"] > SH["edge_radius"]:        # inside follows the top rounding, so the wall stays even
        ri = SH["top_radius"] - max(TS, TT)
        ce = [e for e in cav.edges() if abs(e.center().Z - (H - TT)) < 1e-6 and abs(abs(e.center().X) - (W / 2 - TS)) < 1e-6]
        if ri > 0.5 and ce: cav = fillet(ce, ri)
    under = slope_loc(on_slope(0, 0)) * Pos(0, 0, -RIM_T) * Box(1000, 1000, 1000, align=(C, C, MX))
    body = lower - (cav & under)
    if INSET:                                       # through the seat frame only
        body -= slope_loc(on_slope((ou0 + ou1) / 2, (ov0 + ov1) / 2)) * Pos(0, 0, -0.5) * Box(ou1 - ou0, ov1 - ov0, RIM_T + 4)
    else:
        body -= slope_loc(on_slope((ou0 + ou1) / 2, (ov0 + ov1) / 2)) * Box(ou1 - ou0, ov1 - ov0, 30)
    if WRAP:                                        # ledges behind the cover's lower strip: both sides + along the bottom
        pu = plate_rect[0]; zsb = PL["rear_border"]; yl0, yl1 = D - TR - 1.5, D - TR + 0.01
        for sx in (-1, 1):
            body += box(sx * (pu - PL["seat_sides"]), sx * (W / 2 - TS + 0.01), yl0, yl1, zsb - 1, RWH + 8) & below & lower
        nw = US["cable_d"] + 1.5 if US["type"] == "slot" else (US["panel_hole_spacing"] + 5.2 if US["type"] == "panel" else 0)
        ledge = box(-pu, pu, yl0, yl1, TB - 0.01, zsb + 1.5)
        if nw: ledge -= box(-nw / 2, nw / 2, yl0 - 1, yl1 + 1, TB - 1, zsb + 3)
        body += ledge & lower
    if INSET and PL["side_frame_t"] < RIM_T:        # thin the seat at the sides so the ESP32's pins fit under it
        st, mid = PL["side_frame_t"], slope_loc(on_slope(0, (ov0 + ov1) / 2))
        wseat = W / 2 - TS - ou1
        for sx in (-1, 1):
            body -= mid * Pos(sx * (ou1 + wseat / 2), 0, -(RIM_T + st) / 2) * Box(wseat + 0.02, ov1 - ov0, RIM_T - st)

    # plate screws: bosses with M3 heat-set inserts, square to the back
    rear_pts = []
    if WRAP:                                        # top row into the seat on the slope, bottom row straight into the lower strip
        pu, pv0, pv1 = plate_rect; e5 = PL["screw_edge"]
        tc = top_corner()
        if tc:                                      # on the curved corner, e5 in from the edge, at 45°
            ue, ve = tc[0], tc[1]; a, b = pu - ue - e5, pv1 - ve - e5
            cu, cv = ue + a * math.cos(math.radians(45)), ve + b * math.sin(math.radians(45))
        else:
            cu, cv = pu - e5, pv1 - e5
        pts = [(-cu, cv), (cu, cv)] + [(x, pv1 - e5) for x in PL["inset_screws_top_x"]]
        zs = PL["rear_border"] + PL["gap"] + e5 + 0.5
        rear_pts = [(-pu + e5, zs), (pu - e5, zs)] + [(x, zs) for x in PL["inset_screws_bottom_x"]]
    elif INSET:                                     # 4 corners + the same extras along the top and the bottom
        pu, pv0, pv1 = plate_rect; e5 = PL["screw_edge"]
        pts = [(-pu + e5, pv1 - e5), (pu - e5, pv1 - e5), (-pu + e5, pv0 + e5), (pu - e5, pv0 + e5)]      # 4 corners
        pts += [(x, pv1 - e5) for x in PL["inset_screws_top_x"]] + [(x, pv0 + e5) for x in PL["inset_screws_bottom_x"]]
    else:
        m = rim / 2
        pts = [(u0 + m, v0 + m), (u1 - m, v0 + m), (u0 + m, v1 - m), (u1 - m, v1 - m)]      # corners
        pts += [(x, v1 - m) for x in PL["screws_top_x"]] + [(x, v0 + m) for x in PL["screws_bottom_x"]]
    engage = PL["screw_len"] - PL["thickness"]
    ins_depth = PL["insert_len"] + 1.0
    step = (PL["insert_d"] - M3_PILOT) / 2
    pilot_depth = max(engage + 1.5, ins_depth + step + 0.5)
    tip = M3_PILOT / 2
    boss_len = pilot_depth + tip + 0.8
    paths = None                                    # keep every screen's straight-in path clear of the boss ends
    for (cx, cz) in CENTERS:
        for sl in {0.0, SLACK}:
            pth = disp_loc(cx, cz) * (Pos(0, -sl, -GLASS_T - 14) * extrude(pcb_outline(0.3), 14))
            paths = pth if paths is None else paths + pth
    locs = [slope_loc(on_slope(u, v)) for (u, v) in pts] + [rear_loc(x, z) for (x, z) in rear_pts]
    for i, Lc in enumerate(locs):
        b_ = Lc * (Pos(0, 0, -boss_len) * cyl(PL["boss_d"] / 2, boss_len))
        if i >= len(pts):                           # strip screws: a web down to the floor carries the boss
            x, z = rear_pts[i - len(pts)]
            b_ += box(x - 2.0, x + 2.0, D - TR - boss_len, D - TR + 0.01, TB - 0.01, z)
        body += (b_ & lower) - paths
    for Lc in locs:
        body -= Lc * (Pos(0, 0, -ins_depth) * cyl(PL["insert_d"] / 2, ins_depth + 0.01))
        body -= Lc * (Pos(0, 0, -ins_depth - step) * Cone(M3_PILOT / 2, PL["insert_d"] / 2, step + 0.01, align=(C, C, MN)))
        body -= Lc * (Pos(0, 0, -pilot_depth) * cyl(M3_PILOT / 2, pilot_depth + 0.01))
        body -= Lc * (Pos(0, 0, -pilot_depth - tip) * Cone(0.05, M3_PILOT / 2, tip + 0.01, align=(C, C, MN)))   # pointed end: no flat ceiling

    hold, lips = holder_and_lips()
    body += hold & lower
    if lips is not None: body += lips & lower
    for (cx, cz) in CENTERS:
        cut, add_ = windows()
        if add_ is not None: body += disp_loc(cx, cz) * add_
        body -= disp_loc(cx, cz) * cut

    e = esp_layout()
    e_alt = esp_alt()
    holders = []
    for lay in (e, e_alt):
        eh = esp_holder(lay)
        if eh is not None: body += eh & lower; holders.append(eh)
    snaps = None
    if SNAP:
        sn_add, sn_cut = screen_snaps()
        body -= sn_cut
        snaps = sn_add & lower                     # the top arms end inside the sloped wall, never in the cover's recess
        body += snaps

    spot = usb_spot(e)
    if spot and spot[0] == "rear" and not WRAP:
        p = spot[1]
        if US["type"] == "panel":                 # robot style: flange flat on the OUTSIDE, socket through the slot, nuts inside
            fw, fh = US["panel_flange"]; rc = US["panel_recess"]
            if rc > 0: body -= box(p.X - fw / 2 - 0.3, p.X + fw / 2 + 0.3, D - rc, D + 2, p.Z - fh / 2 - 0.3, p.Z + fh / 2 + 0.3)
            sw, sh_ = US["panel_slot"]
            with BuildSketch(Plane.XZ) as sk: SlotCenterToCenter(max(0.01, sw - sh_), sh_)
            body -= Pos(p.X, D + 1, p.Z) * extrude(sk.sketch, TR + 2)
            for sx in (-1, 1):
                body -= Pos(p.X + sx * US["panel_hole_spacing"] / 2, D + 1, p.Z) * Rot(90, 0, 0) * cyl(US["panel_hole_d"] / 2, TR + 3)
        else:                                     # plain hole the cable (and its plug) passes through
            sw, sh_ = US["slot"]
            with BuildSketch(Plane.XZ) as sk: RectangleRounded(sw, sh_, min(US["slot_corner_r"], sh_ / 2 - 0.01))
            body -= Pos(p.X, D + 1, p.Z) * extrude(sk.sketch, TR + 2)
    if spot and spot[0] == "side":
        p, sgn = spot[1], e["sgn"]
        dw, dh = US["direct_hole"]; rw, rh, rd = US["direct_recess"]
        body -= box(p.X - sgn * (TS + 1), p.X + sgn * 1, p.Y - dw / 2, p.Y + dw / 2, p.Z - dh / 2, p.Z + dh / 2)
        body -= box(p.X - sgn * rd, p.X + sgn * 1, p.Y - rw / 2, p.Y + rw / 2, p.Z - rh / 2, p.Z + rh / 2)

    # screwdriver holes in the lower back wall, straight behind each screen's tab screws (screens go in before the ESP32)
    tool_paths = []
    if DS["mount"] == "tab_screws" and DS["tab"] == "down" and WRAP:       # cover off: straight in from behind
        for (cx, cz) in CENTERS:
            for (hx, hy) in TAB_HOLES:
                head = disp_loc(cx, cz) * Pos(hx, hy, -GLASS_T - PCB_T - 1.6)
                a_ = Vector(head.position.X, head.position.Y, head.position.Z)
                tool_paths.append((a_, Vector(a_.X, D + 2, a_.Z)))
    elif DS["mount"] == "tab_screws" and DS["tab"] == "down" and DS["tool_holes"]:
        rh = DS["tool_hole_d"] / 2
        sw = (US["slot"][0] if US["type"] == "slot" else US["panel_slot"][0]) / 2 if spot and spot[0] == "rear" else -99
        ux = spot[1].X if spot and spot[0] == "rear" else 0.0
        for (cx, cz) in CENTERS:
            for (hx, hy) in TAB_HOLES:
                head = disp_loc(cx, cz) * Pos(hx, hy, -GLASS_T - PCB_T - 1.6)          # top of an M2 pan head
                hp = Vector(head.position.X, D + 1, head.position.Z)
                if abs(hp.X - ux) < sw + 2.25 + rh:                                    # keep clear of the USB hole: tilt a few degrees
                    hp = Vector(ux + math.copysign(sw + 2.25 + rh, hp.X - ux), hp.Y, hp.Z)
                body -= Pos(hp.X, D + 1, hp.Z) * Rot(90, 0, 0) * cyl(rh, TR + 2)
                tool_paths.append((Vector(head.position.X, head.position.Y, head.position.Z), hp))

    rear_btns = []
    if BU["location"] == "rear_wall":
        for i in range(int(BU["count"])):
            x = BU["x"][i]; rear_btns.append((x, BU["z"]))
            body -= Pos(x, D + 1, BU["z"]) * Rot(90, 0, 0) * cyl(BU["hole_d"] / 2, TR + 3)
            if TR - BU["panel_t"] > 0.05:
                body -= Pos(x, D - BU["panel_t"], BU["z"]) * Rot(90, 0, 0) * cyl(BU["nut_clear_d"] / 2, 20)

    if BT["velcro_recess"]:
        vw, vd = BT["velcro_recess_size"]
        vd = min(vd, D - 2 * SH["edge_radius"] - 4); vw = min(vw, W - 2 * SH["edge_radius"] - 4)
        dep, R = BT["velcro_recess_depth"], BT["curve_radius"]
        if R <= 0:
            body -= Pos(0, D / 2, -0.01) * Box(vw, vd, dep + 0.01, align=(C, C, MN))
        else:                                        # curved bottom: a pocket of even depth that follows the curve
            if BT["curve_axis"] == "side_to_side":
                shell = Pos(0, D / 2, -R) * Rot(90, 0, 0) * (Cylinder(R + dep, vd) - Cylinder(R - 1, vd + 1))
            else:
                shell = Pos(0, D / 2, -R) * Rot(0, 90, 0) * (Cylinder(R + dep, vw) - Cylinder(R - 1, vw + 1))
            body -= shell & box(-vw / 2, vw / 2, D / 2 - vd / 2, D / 2 + vd / 2, -R, H)
    if EX["cable_tie_anchors"]:
        for (x, y) in EX["cable_tie_points"]:         # little bridges on the floor: a tie goes under the bar
            body += box(x - 4.5, x + 4.5, y - 1.0, y + 1.0, TB + 1.8, TB + 3.3)
            for sx in (-1, 1): body += box(x + sx * 3.0, x + sx * 4.5, y - 1.0, y + 1.0, TB - 0.01, TB + 1.81)

    # plate = the flat back face pushed out by its thickness
    if WRAP:
        pu, pv0, pv1 = plate_rect; zsb, g, vb = PL["rear_border"], PL["gap"], -15.0
        plate = (o - below) & (slope_loc(on_slope(0, 0)) * extrude(outline_sketch(pu, vb, pv1, 0.5, 0.0), PL["thickness"] + 3))
        plate += o & box(-W, W, D - TR, D + 1, -10, H) & (Pos(0, D + 1, 0) * extrude(xz_rrect(2 * pu, zsb + g, RWH + 20, PL["corner_r"]), TR + 1))
        if US["type"] == "slot" and spot and spot[0] == "rear":                # notch for the cable in the bottom edge
            nw = US["cable_d"] + 1.5; zc = US["z"]
            plate -= box(spot[1].X - nw / 2, spot[1].X + nw / 2, D - TR - 1, D + 1, zsb - 1, zc)
            plate -= Pos(spot[1].X, D + 1, zc) * Rot(90, 0, 0) * cyl(nw / 2, TR + 2)
        elif spot and spot[0] == "rear" and US["type"] == "panel":           # panel socket mounts on the cover's strip
            p = spot[1]; sw, sh_ = US["panel_slot"]
            with BuildSketch(Plane.XZ) as sk: SlotCenterToCenter(max(0.01, sw - sh_), sh_)
            plate -= Pos(p.X, D + 1, p.Z) * extrude(sk.sketch, TR + 2)
            for sx in (-1, 1):
                plate -= Pos(p.X + sx * US["panel_hole_spacing"] / 2, D + 1, p.Z) * Rot(90, 0, 0) * cyl(US["panel_hole_d"] / 2, TR + 3)
    elif INSET:
        pu, pv0, pv1 = plate_rect
        plate = slope_loc(on_slope(0, 0)) * extrude(outline_sketch(pu, pv0, pv1, PL["corner_r"], 0.0), PL["thickness"])
        if PL["plate_edge_r"] > 0:
            try:
                of = max(plate.faces(), key=lambda f: (f.center() - B).dot(N))
                plate = fillet(of.edges(), PL["plate_edge_r"])
            except Exception as ex:
                note(f"  NOTE: plate edge rounding failed ({type(ex).__name__})")
    elif FLUSH:
        plate = o - below
        if PL["seam"] > 0:                          # the plate's edge band under the rounding is narrow: step down if needed
            f_in = max((f for f in plate.faces() if f.geom_type == GeomType.PLANE and f.normal_at().dot(N) < -0.999), key=lambda f: f.area)
            for L in (PL["seam"], 0.4, 0.3, 0.2):
                try:
                    plate = chamfer(f_in.outer_wire().edges(), L); break
                except Exception:
                    continue
            else:
                note("  NOTE: seam chamfer on the plate failed — try a smaller plate.back_edge_radius")
    else:
        plate = extrude(sf, PL["thickness"], dir=N)
    if not WEDGE and PL["edge_chamfer"] > 0:
        try:
            outer_face = max(plate.faces(), key=lambda f: (f.center() - B).dot(N))
            plate = chamfer(outer_face.edges(), PL["edge_chamfer"])
        except Exception as ex:
            note(f"  NOTE: plate edge chamfer failed ({type(ex).__name__})")
    r_top = PL["csk_d"] / 2
    for i, Lc in enumerate(locs):
        tl = PL["thickness"] if i < len(pts) else TR
        plate -= Lc * (Pos(0, 0, -1) * cyl(PL["clear_d"] / 2, tl + 2))
        plate -= Lc * (Pos(0, 0, tl - PL["csk_depth"]) * Cone(max(0.05, r_top - PL["csk_depth"]), r_top, PL["csk_depth"] + 0.01, align=(C, C, MN)))   # 90° countersink
    btn_pts = []
    if BU["location"] == "plate":
        for i in range(int(BU["count"])):
            b0, b1 = btn_ref if INSET else (ov0, ov1)
            x, v = BU["x"][i], b0 + BU["along_slope"] * (b1 - b0)
            Lc = slope_loc(on_slope(x, v)); btn_pts.append((x, v))
            plate -= Lc * (Pos(0, 0, -1) * cyl(BU["hole_d"] / 2, PL["thickness"] + 2))
            cb = PL["thickness"] - BU["panel_t"]
            if cb > 0.05: plate -= Lc * (Pos(0, 0, -0.01) * cyl(BU["nut_clear_d"] / 2, cb + 0.01))
    if spot and spot[0] == "plate":
        v = ov0 + 0.15 * (ov1 - ov0)
        Lc = slope_loc(on_slope(US["x"], v))
        w, h = US["panel_slot"] if US["type"] == "panel" else US["slot"]
        plate -= Lc * (Pos(0, 0, -1) * Box(w, h, PL["thickness"] + 3, align=(C, C, MN)))
        if US["type"] == "panel":
            for sx in (-1, 1): plate -= Lc * (Pos(sx * US["panel_hole_spacing"] / 2, 0, -1) * cyl(US["panel_hole_d"] / 2, PL["thickness"] + 3))

    clamp = make_clamp() if DS["mount"] == "clamp" else None
    return dict(body=body, plate=plate, outer=o, bounds=bnd, opening=(ou0, ou1, ov0, ov1), screws=pts + rear_pts, rear_screws=rear_pts,
                buttons=btn_pts, rear_buttons=rear_btns, esp=e, esp_alt=e_alt, holders=fuse(holders), clamp=clamp, usb=spot, engage=engage,
                pilot_depth=pilot_depth, boss_len=boss_len, plate_rect=plate_rect, tool_paths=tool_paths, snaps=snaps)

# ── stand-in hardware for the fit check ───────────────────────────────────────────────────
def dummies(m):
    d = {}
    for i, (cx, cz) in enumerate(CENTERS):
        L = disp_loc(cx, cz)
        glass = Pos(0, 0, -GLASS_T) * cyl(GLASS_R, GLASS_T)
        pcb = Pos(0, 0, -GLASS_T - PCB_T) * extrude(pcb_outline(), PCB_T)
        jumpers = Pos(0, HDR_Y, -GLASS_T - PCB_T - DS["jumper_depth"]) * Box(HDR_SPAN + 2.6, 2.6, DS["jumper_depth"], align=(C, C, MN))
        d[f"screen{i}"] = L * (glass + pcb + jumpers)
    d.update(esp_dummies(m["esp"]))
    return _other_dummies(m, d)

def esp_dummies(e, tag=""):
    d = {}
    if e is not None:
        z0, xc, yc, sgn, end = e["z0"], e["xc"], e["yc"], e["sgn"], e["end"]
        far = e["x0"] if sgn > 0 else e["x1"]
        parts = [box(e["x0"], e["x1"], e["y0"], e["y1"], z0, z0 + PCB_T),
                 box(far, far + sgn * MOD_L, yc - MOD_W / 2, yc + MOD_W / 2, z0 - MOD_T, z0),          # module underneath
                 box(far + sgn * MOD_L, end, yc - 10.5, yc + 10.5, z0 - 2.2, z0)]                        # chips, regulator, buttons
        n_pins = 19; row_len = n_pins * ROW_PITCH
        for yy in (e["y0"] + (ES["width"] - 25.4) / 2, e["y1"] - (ES["width"] - 25.4) / 2):              # rows 1" apart
            parts.append(box(xc - row_len / 2, xc + row_len / 2, yy - 1.3, yy + 1.3, z0 + PCB_T, z0 + PCB_T + ES["jumper_height"]))
            sp = (n_pins - 1) / 2 * ROW_PITCH + PAD_R                                                    # pin stubs + solder underneath
            parts.append(box(xc - sp, xc + sp, yy - PAD_R, yy + PAD_R, z0 - STUB, z0))
        u = e["usb"]
        parts.append(Pos(u) * Box(*USB_RX))
        d["esp32" + tag] = fuse(parts)
        if US["type"] != "direct":
            face = end + sgn * ES["usb_overhang"]
            d["usb_plug" + tag] = box(face, face + sgn * PLUG[0], u.Y - PLUG[1] / 2, u.Y + PLUG[1] / 2, u.Z - PLUG[2] / 2, u.Z + PLUG[2] / 2)
    return d

def _other_dummies(m, d):
    spot = m["usb"]
    if spot and spot[0] == "rear" and US["type"] == "panel":
        p = spot[1]; fw, fh = US["panel_flange"]; back = D - US["panel_recess"]       # flange's back face
        end = back - US["panel_body_len"]
        with BuildSketch(Plane.XZ) as sk: SlotCenterToCenter(9.2 - 3.6, 3.6)          # USB-C shaped body
        parts = [Pos(p.X, back, p.Z) * extrude(sk.sketch, back - end)]
        for sx in (-1, 1):
            parts.append(Pos(p.X + sx * US["panel_hole_spacing"] / 2, D - TR, p.Z) * Rot(90, 0, 0) * Cylinder(2.3, 1.6, align=(C, C, MN)))   # M2 nuts
        d["panel_usb"] = fuse(parts)
        d["usb_cable_room"] = Pos(p.X, end, p.Z) * Rot(90, 0, 0) * cyl(3.0, US["cable_room"])                  # cable needs to leave straight first
    if spot and spot[0] == "rear" and US["type"] == "slot":
        p = spot[1]
        d["usb_cable_room"] = Pos(p.X, D - TR, p.Z) * Rot(90, 0, 0) * cyl(US["cable_d"] / 2, US["cable_room"])    # the cable's straight run inside
    btn = []
    wr = BU["wire_room"]
    for (x, v) in m["buttons"]:
        btn.append(slope_loc(on_slope(x, v)) * (Pos(0, 0, -BU["body_length"]) * cyl(BU["body_d"] / 2, BU["body_length"])
                                                + Pos(0, 0, -BU["body_length"] - wr) * cyl(3.0, wr + 0.01)))
    for (x, z) in m["rear_buttons"]:
        btn.append(Pos(x, D - BU["panel_t"], z) * Rot(90, 0, 0) * (cyl(BU["body_d"] / 2, BU["body_length"]) + Pos(0, 0, BU["body_length"]) * cyl(3.0, BU["wire_room"])))
    if btn: d["buttons"] = fuse(btn)
    return d

def vol(a, b):
    try:
        r = a & b
        return (r.volume if r is not None else 0.0), r
    except Exception:
        return 0.0, None

def where(r):
    bb = r.bounding_box()
    return f"x[{bb.min.X:.1f},{bb.max.X:.1f}] y[{bb.min.Y:.1f},{bb.max.Y:.1f}] z[{bb.min.Z:.1f},{bb.max.Z:.1f}]"

# ── checks ──────────────────────────────────────────────────────────────────────────────
def fit_check(m, parts):
    hw = dummies(m); bad = 0
    for hn, h in hw.items():
        for pn, p in parts.items():
            v, r = vol(h, p)
            if v > 0.5: note(f"  CLASH {hn} vs {pn}: {v:.1f} mm³ at {where(r)}"); bad += 1
    names = list(hw)
    for i in range(len(names)):
        for j in range(i + 1, len(names)):
            v, r = vol(hw[names[i]], hw[names[j]])
            if v > 0.5: note(f"  CLASH {names[i]} vs {names[j]}: {v:.1f} mm³ at {where(r)}"); bad += 1
    pn = list(parts)
    for i in range(len(pn)):
        for j in range(i + 1, len(pn)):
            v, r = vol(parts[pn[i]], parts[pn[j]])
            if v > 0.5: note(f"  OVERLAP {pn[i]} vs {pn[j]}: {v:.1f} mm³ at {where(r)}"); bad += 1
    if m["esp_alt"] is not None:                   # board in the other holder instead
        alt = esp_dummies(m["esp_alt"], "_alt"); side = "left" if ES["side"] == "right" else "right"
        others = {k: v for k, v in hw.items() if k not in ("esp32", "usb_plug")}
        alt_bad = 0
        for an, a_ in alt.items():
            for nm, sh in list(parts.items()) + list(others.items()):
                v, r = vol(a_, sh)
                if v > 0.5: note(f"  CLASH (ESP32 on the {side}) {an} vs {nm}: {v:.1f} mm³ at {where(r)}"); alt_bad += 1
        bad += alt_bad
        m["alt_dummies"] = alt
        if not alt_bad: note(f"  ESP32 in the {side}-wall holder instead: also fits")
    # screwdriver (Ø3 shaft) from outside, through its hole, to each tab screw — the ESP32 isn't in yet
    for (a_, b_) in m["tool_paths"]:
        d_ = b_ - a_; L_ = d_.length
        shaft = Plane(origin=a_ + d_.normalized() * 0.3, z_dir=d_.normalized()).location * Cylinder(1.5, L_ - 0.3, align=(C, C, MN))
        v, r = vol(shaft, parts["body"])
        if v > 0.5: note(f"  BLOCKED: screwdriver to the tab screw at x = {a_.X:.1f} hits the pod — {v:.1f} mm³ at {where(r)}"); bad += 1
    # each screen must go in straight from behind (before the ESP32 goes in)
    for i, (cx, cz) in enumerate(CENTERS):
        path = disp_loc(cx, cz) * (Pos(0, -SLACK, -GLASS_T - 12) * extrude(pcb_outline(), 12))      # last 12 mm straight in
        v, r = vol(path, parts["body"] - m["snaps"] if m.get("snaps") is not None else parts["body"])   # snap hooks bend aside
        if v > 0.5: note(f"  BLOCKED: screen{i} can't be pushed into its pocket — {v:.1f} mm³ in the way at {where(r)}"); bad += 1
    return bad, hw

def printability(shape, up, limit=50.5):
    import numpy as np
    v, t = shape.tessellate(0.15, 0.2)
    V = np.array([[p.X, p.Y, p.Z] for p in v]); T = V[np.array(t)]
    up = np.array(up, float); up /= np.linalg.norm(up)
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); a = np.linalg.norm(n, axis=1) / 2
    n /= (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)
    h = T @ up; hmin = h.min()
    on_bed = np.abs(h - hmin).max(axis=1) < 0.3
    first_mm = (h - hmin).max(axis=1) < 0.9          # chamfers in the first ~4 layers print fine (like elephant-foot chamfers)
    over = ((n @ up) < -np.sin(np.radians(limit))) & ~on_bed & ~first_mm
    return a[over].sum(), a[on_bed].sum(), h.max() - hmin

def to_print(shape, down=None):
    """Turn so the face with outward normal `down` (default: the back, N) faces the bed; sit it on z = 0, centred."""
    v = N if down is None else down
    th = math.degrees(math.atan2(v.Y, v.Z)) + 180.0
    s = Rot(th, 0, 0) * shape
    bb = s.bounding_box()
    return Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z) * s

def report_design(m):
    b = m["body"].bounding_box()
    note(f"{NAME}: {b.size.X:.1f} wide × {b.size.Y:.1f} deep × {b.size.Z:.1f} tall, back at {SLOPE_ANGLE:.0f}° "
         f"(your original: 142.4 × 50 × 57, back ≈ 49°)")
    r = SH["edge_radius"]
    if r > min(TS, TT):
        thin = r - math.hypot(max(r - TS, 0), max(r - TT, 0))
        note(f"  outside edges r{r:g} → thinnest corner {thin:.1f} mm" + ("  ← WARNING: below 1.6 mm, use a smaller edge_radius or thicker walls" if thin < 1.6 else ""))
    if SH["top_radius"] > SH["edge_radius"]:
        note(f"  top flows into the sides with an r{SH['top_radius']:g} rounding (inside follows at r{SH['top_radius'] - max(TS, TT):g}, walls stay {min(TS, TT):g} mm)")
    note(f"  screens: {DS['spacing']:g} mm apart, centres {DS['center_height']:g} mm up, tab {DS['tab']}; window Ø{DS['window_d']:g} edge '{DS['window_edge']}'; mount '{DS['mount']}'"
         + (f" + far-edge lip ({LIP_OVER:g} mm)" if USE_LIP else ""))
    if DS["tab"] == "up": note("  firmware: tabs up → set DISPLAY_ROTATION to 2 in src/config.h")
    for (cx, cz) in CENTERS[:1]:
        lo = cz - (TAB_END if DS["tab"] == "down" else PCB_R) - SLACK
        hi = cz + (PCB_R if DS["tab"] == "down" else TAB_END) + (SLACK if DS["tab"] == "up" else 0)
        if lo < TB - 0.05 or hi > H - TT + 0.05:
            note(f"  WARNING: a screen spans z {lo:.1f}..{hi:.1f} but the inside is only {TB:g}..{H - TT:g} — move center_height")
    e = m["esp"]
    if e is not None:
        note(f"  ESP32: flat, module side down, {e['x0']:.1f}..{e['x1']:.1f} left-right, board {e['z0']:.1f} mm up, USB-C on the {ES['usb_end']} end"
             + (f" (moved to x = {e['xc']:.1f} so its port meets the side wall)" if US["type"] == "direct"
                else f" (against the {ES['side']} wall)" if e["wall_end"] else ""))
        if m["esp_alt"] is not None:
            note(f"    + a mirror-image holder on the {'left' if ES['side'] == 'right' else 'right'} wall (board the other way round, USB-C still toward the middle)")
        if e["wall_end"] and e["wall_end"] == e["sgn"] and US["type"] != "direct":
            note("    WARNING: its USB-C end faces the wall it's pushed against — set esp32.usb_end to the other side")
        L = e["z0"] + PCB_T + 0.2 - TB                       # finger length, floor to hook
        strain = 3 * CLIP_T * HOOK_OVER / (2 * L * L)
        if ES["holder"]:
            clear = ES["length"] / 2 - ((19 - 1) / 2 * ROW_PITCH + PAD_R) - END_LEDGE
            note(f"    drops straight into 4 corner cradles (ledge {END_LEDGE:g} mm under each end, {clear:.2f} mm short of the first pins'"
                 f" solder; side guides {GUIDE_GAP:g} mm off each long edge)" + (" + a pillar under the module" if ES.get("module_support", False) else ""))
            note(f"    2 snap hooks at each end reach {HOOK_OVER:g} mm over the board (fingers bend {strain * 100:.1f}% — PETG/ASA fine below ~3%);"
                 f" room end to end {ES['length'] + 2 * CLIP_GAP:.2f} for a {ES['length']:g} mm board, still held if it's up to"
                 f" {HOOK_OVER - 2 * CLIP_GAP - 0.3:.1f} mm shorter")
            if clear < 0.1: note("    WARNING: the corner ledges reach the header pins' solder — lower esp32.end_ledge")
    spot = m["usb"]
    if spot:
        kind = spot[0]
        if kind == "rear":
            r_ = SH["edge_radius"]
            if US["type"] == "panel":                # flange must sit flat (on the recess floor) clear of the rounded bottom edge
                rc = min(US["panel_recess"], r_)
                flat_from = r_ - math.sqrt(max(r_ * r_ - (r_ - rc) ** 2, 0)) if r_ > 0 else 0
                lowest = max(flat_from + US["panel_flange"][1] / 2 + 0.2, TB + 0.3 + 2.3)
            elif WRAP:
                lowest = PL["rear_border"] + US["cable_d"] / 2 + 0.2
            else:
                lowest = TB + 0.3 + US["slot"][1] / 2
            what = "panel socket" if US["type"] == "panel" else ("cable through a notch in the cover's bottom edge" if WRAP else f"cable through a {US['slot'][0]:g} × {US['slot'][1]:g} slot")
            note(f"  USB-C: {what} in the rear wall at x = {US['x']:g}, {US['z']:g} mm up (lowest that fits: {lowest:.1f} mm)")
            if US["z"] < lowest - 0.05: note("    WARNING: the hole runs into the rounded bottom edge / floor")
        elif kind == "side":
            note(f"  USB-C: ESP32's own port through the {'right' if e['sgn'] > 0 else 'left'} side, {spot[1].Z:.1f} mm up")
        else:
            note(f"  USB-C: {US['type']} hole in the back plate (not fit-checked — check the socket clears the ESP32)")
    if WRAP:
        pu, pv0, pv1 = m["plate_rect"]
        nt, nb = len(m["screws"]) - len(m["rear_screws"]), len(m["rear_screws"])
        note(f"  back cover: inset, {2 * pu:.1f} mm wide, covers the sloped back AND the lower back wall down to a"
             f" {PL['rear_border']:g} mm border, flush, {PL['gap']:g} mm gap; {nt} screws along the top + {nb} straight into the lower strip")
        note("    with it off the whole back is open: screens, ESP32 and wiring all reachable straight from behind")
    elif INSET:
        pu, pv0, pv1 = m["plate_rect"]
        note(f"  back plate: inset {2 * pu:.1f} × {pv1 - pv0:.1f} mm panel in a recess, flush, {PL['gap']:g} mm gap, framed by the body; "
             f"{len(m['screws'])} screws ({len(m['screws']) // 2} along the top, {len(m['screws']) - len(m['screws']) // 2} along the bottom)")
    else:
        note(f"  back plate: {'flush — the back 3 mm of the wedge, its edges continue the top, back wall and sides, ' + str(PL['seam']) + ' mm seam groove' if FLUSH else 'sits on top of the back'}")
    note(f"  buttons: {int(BU['count'])} on the {'back plate' if BU['location'] == 'plate' else 'rear wall'} (x = {', '.join(f'{x:g}' for x in BU['x'][:int(BU['count'])])})")

def button_report(m, parts, hw):
    """Smallest gap from each button (body + wire room) to the pod and to the other hardware."""
    if not m["buttons"] and not m["rear_buttons"]: return
    others = {k: v for k, v in hw.items() if k != "buttons"}
    spots = [(x, slope_loc(on_slope(x, v))) for (x, v) in m["buttons"]]
    names = ["left", "centre", "right"] + [f"#{i}" for i in range(3, 10)]
    note(f"  (each button = Ø{BU['body_d']:g} × {BU['body_length']:g} mm body + {BU['wire_room']:g} mm for the soldered wires)")
    for i, (x, Lc) in enumerate(spots):
        b = Lc * (Pos(0, 0, -BU["body_length"]) * cyl(BU["body_d"] / 2, BU["body_length"]))
        w = Lc * (Pos(0, 0, -BU["body_length"] - BU["wire_room"]) * cyl(3.0, BU["wire_room"]))
        inner = parts["body"] & (Lc * (Pos(0, 0, -60) * cyl(30, 60 - 0.3)))        # the pod, minus the plate seat around it
        gaps = []
        for nm, sh in [("pod", inner)] + list(others.items()):
            try: gaps.append((min(b.distance_to(sh), w.distance_to(sh) + 0.0), nm))
            except Exception: pass
        g, nm = min(gaps)
        extra = ""
        if m.get("alt_dummies"):
            ga = min(b.distance_to(m["alt_dummies"]["esp32_alt"]), w.distance_to(m["alt_dummies"]["esp32_alt"]))
            extra = f"; {ga:.1f} mm with the ESP32 on the {'left' if ES['side'] == 'right' else 'right'}"
            if "usb_plug_alt" in m["alt_dummies"]:
                ga2 = min(b.distance_to(m["alt_dummies"]["usb_plug_alt"]), w.distance_to(m["alt_dummies"]["usb_plug_alt"])); g2 = min(ga, ga2)
                extra = f"; {g2:.1f} mm with the ESP32 on the {'left' if ES['side'] == 'right' else 'right'}"
        note(f"  {names[i]:6s} button (x = {x:g}): {g:.1f} mm clear of the nearest thing ({nm}){extra}")

def screw_report(m):
    t, L, eng = PL["thickness"], PL["screw_len"], m["engage"]
    cs_full = PL["csk_d"] / 2 - PL["clear_d"] / 2
    note(f"  back plate: {len(m['screws'])}× M3×{L:g} countersunk (DIN 7991 / ISO 10642) → M3×{PL['insert_len']:g} brass heat-set inserts")
    note(f"    plate {t:g} mm: 90° countersink Ø{PL['csk_d']:g} (head flush), then {t - cs_full:.1f} mm of Ø{PL['clear_d']:g} clearance — the screw passes freely")
    ok = PL["insert_len"] - 0.7 <= eng <= PL["insert_len"] + 3.0
    note(f"    the screw bites {eng:.1f} mm into the Ø{PL['insert_d']:g} × {PL['insert_len'] + 1.0:.1f} insert hole ({'OK' if ok else 'CHECK the screw length'});"
         f" Ø{M3_PILOT:g} pilot below to {m['pilot_depth']:.1f} mm so a longer screw can't bottom out; boss {m['boss_len']:.1f} mm long")
    if t - cs_full < 0.8: note("    WARNING: plate too thin for a flush M3 head")
    if DS["mount"] == "tab_screws":
        if DS["tab_screw"] == "insert":
            skin = TF - (M2_INSERT_L + 0.2 - GLASS_T)
            note(f"  screens: 2× M2×4 each through the tab holes into M2×3 heat-set inserts ({skin:.1f} mm of front wall left in front)")
        else:
            skin = TF - (3.4 - GLASS_T)
            note(f"  screens: 2× M2×5 each, self-tapping through the tab holes into Ø{M2_PILOT:g} pilots ({skin:.1f} mm of front wall left in front)")
        if m["tool_paths"] and WRAP:
            note("    screwdriver: back cover off, straight in from behind to every tab screw (path checked); fit the screens before the ESP32")
        elif m["tool_paths"]:
            far = max((b_ - a_).length for a_, b_ in m["tool_paths"])
            tilt = max(math.degrees(math.acos(abs((b_ - a_).normalized().Y))) for a_, b_ in m["tool_paths"])
            note(f"    screwdriver: straight in through the {len(m['tool_paths'])} Ø{DS['tool_hole_d']:g} holes in the lower back wall —"
                 f" needs a precision PH0 with a shaft ≥ {math.ceil((far + 8) / 5) * 5:.0f} mm (at most {tilt:.0f}° off straight); fit the screens before the ESP32")
        elif DS["tab"] == "up":
            note("    tabs up: the screws are at the top, behind the top wall — only reachable at an angle through the back opening")
        if skin < 0.8: note("    WARNING: thin skin in front of the screw — a screw tip could mark the front")
    if DS["mount"] == "clamp":
        note("  screens: printed clamp + 4× M2×4 each into Ø1.6 pilots")
    if SNAP:
        lt = CENTERS[0][1] - (TAB_END - 5.83) - 0.5 - TB
        st = 3 * SNAP_TAB_T * SNAP_TAB_OVER / (2 * lt * lt)
        la = 16 - 2.0
        sa = 3 * SNAP_TOP_T * SNAP_OVER / (2 * la * la)
        note(f"  screens: snap in, no screws — 2 hooks grip the sides of each tab, a springy arm from the top wall grips the top edge"
             f" ({SNAP_TAB_OVER:g} / {SNAP_OVER:g} mm over the PCB). Push each screen straight in until it clicks; made to go in once")
        note(f"    tab posts bend {st * 100:.1f}%, top arms {sa * 100:.1f}% while the screen goes in (PETG/ASA fine below ~3% for a one-time snap)")
        if DS["tab"] != "down": note("    WARNING: snap assumes tab = \"down\"")

def hardware_list(m):
    n_plate = len(m["screws"])
    note(f"  {n_plate}× M3×{PL['screw_len']:g} countersunk screw + {n_plate}× M3×{PL['insert_len']:g} brass heat-set insert (OD ~4.6, e.g. Ruthex / CNC Kitchen)")
    if DS["mount"] == "tab_screws":
        note("  6× M2×4 screw + 6× M2×3 heat-set insert" if DS["tab_screw"] == "insert" else "  6× M2×5 self-tapping screw (pan head; M1.6 if M2 is tight in the PCB holes)")
    elif DS["mount"] == "clamp":
        note("  12× M2×4 screw (clamps)")
    elif SNAP:
        note("  no screws for the screens (snap-in)")
    if US["type"] == "slot" and m["usb"]:
        note("  your USB-C cable" + (" (it sits in a notch in the cover)" if WRAP else " (its plug goes through the slot)") + " + 1 zip tie to the strain-relief bridge inside")
    if US["type"] == "panel" and m["usb"] and m["usb"][0] in ("rear", "plate"):
        note("  1× panel-mount USB-C socket (flange with 2 holes, mounted from outside) + 2× M2×6 + 2× M2 nut, short USB-C cable to the ESP32")
    note(f"  {int(BU['count'])}× 7 mm panel-mount momentary button (yours)")
    note("  Velcro on the bottom" + (f" (recess {BT['velcro_recess_size'][0]:g} × {BT['velcro_recess_size'][1]:g} × {BT['velcro_recess_depth']:g})" if BT["velcro_recess"] else ""))

# ── fit-test pieces ───────────────────────────────────────────────────────────────────────
def fit_tests(m):
    """Small pieces cut from the real model, already lying flat, to check fits in your filament first."""
    body = m["body"]
    out = {}
    # 1. one screen pocket (centre screen): front wall + holder + lip + tab-screw pilots — print front face down
    s1 = (body & box(-26, 26, -1, TF + POCKET_D + 17, -0.1, H + 0.1)) if SNAP else body & box(-26, 26, -1, TF + POCKET_D + 1.4, TB + 0.3, H - TT - 0.3)
    if m["holders"] is not None: s1 = s1 - m["holders"]           # leave the ESP32 ledges out of this one
    out["test1_screen_pocket"] = Rot(90, 0, 0) * s1
    # 2. ESP32 holder: floor, ledges, snap hooks and the wall hooks — print as is (floor down)
    e = m["esp"]
    if e is not None:
        wx = e["wall_end"] * (W / 2 + 1) if e["wall_end"] else (e["x1"] + 4 if e["sgn"] < 0 else e["x0"] - 4)
        x0 = min(e["x0"] - 4, wx); x1 = max(e["x1"] + 4, wx)
        ya = max(e["y0"] - 3, TF + POCKET_D + 0.01)                # start behind the screen mount (keeps it out of this piece)
        cut2 = box(x0, x1, ya, e["y1"] + 3, -0.1, e["z0"] + PCB_T + 3)
        s2 = (body + box(x0, x1, ya, e["y1"] + 3, 0, TB)) & cut2 & m["outer"]   # Velcro recess filled: flat bottom
        out["test2_esp32_holder"] = s2
    # 3. USB-C hole in a strip of the rear wall — print outside face down
    p = m["usb"][1] if m["usb"] and m["usb"][0] == "rear" and not WRAP else None    # (wrap: the cable just sits in a notch)
    if p is not None:
        s3 = body & box(p.X - 15, p.X + 15, D - TR - 0.6, D + 1, -0.1, RWH)
        out["test3_usb_hole"] = Rot(-90, 0, 0) * s3
    # 4. one insert boss + one countersunk plate hole + one button hole, flat
    ins_depth = PL["insert_len"] + 1.0; step = (PL["insert_d"] - M3_PILOT) / 2
    pd = m["pilot_depth"]; hgt = m["boss_len"]
    blk = Box(14, 14, hgt, align=(C, C, MN))
    blk -= Pos(0, 0, hgt - ins_depth) * cyl(PL["insert_d"] / 2, ins_depth + 0.01)
    blk -= Pos(0, 0, hgt - ins_depth - step) * Cone(M3_PILOT / 2, PL["insert_d"] / 2, step + 0.01, align=(C, C, MN))
    blk -= Pos(0, 0, hgt - pd) * cyl(M3_PILOT / 2, pd)
    t = PL["thickness"]; r_top = PL["csk_d"] / 2
    pl = Pos(24, 0, 0) * Box(30, 16, t, align=(C, C, MN))
    pl -= Pos(16, 0, -1) * cyl(PL["clear_d"] / 2, t + 2)
    cb = t - BU["panel_t"]
    pl -= Pos(29, 0, -1) * cyl(BU["hole_d"] / 2, t + 2)
    if INSET:                                       # printed like the plate: outside (countersink side) down
        pl -= Pos(16, 0, -0.01) * Cone(r_top, max(0.05, r_top - PL["csk_depth"]), PL["csk_depth"] + 0.01, align=(C, C, MN))
        if cb > 0.05: pl -= Pos(29, 0, t - cb) * cyl(BU["nut_clear_d"] / 2, cb + 0.01)
    else:                                           # printed inside face down: countersink side up
        pl -= Pos(16, 0, t - PL["csk_depth"]) * Cone(max(0.05, r_top - PL["csk_depth"]), r_top, PL["csk_depth"] + 0.01, align=(C, C, MN))
        if cb > 0.05: pl -= Pos(29, 0, -0.01) * cyl(BU["nut_clear_d"] / 2, cb + 0.01)
    out["test4_insert_screw_button"] = blk + pl
    if INSET:                                       # 5. one corner of the recess + seat + insert boss, and the matching plate corner
        pu, pv0, pv1 = m["plate_rect"]
        cu, cv = -pu + 9, pv1 - 9
        win = slope_loc(on_slope(cu, cv)) * Box(26, 26, 40)
        bc = to_print(body & win)
        pc = to_print(m["plate"] & win, N)
        bbb = bc.bounding_box()
        out["test5_recess_corner"] = bc + Pos(bbb.size.X / 2 + 18, 0, 0) * pc
        if WRAP:                                    # 7. bottom corner: the bend + lower strip, its ledges, a strip screw
            x0_ = -pu + 9
            win = box(x0_ - 13, x0_ + 13, D - 22, D + 2, PL["rear_border"] - 3, RWH + 14)
            bc2 = to_print(body & win); pc2 = to_print(m["plate"] & win, N)
            out["test7_cover_bottom_corner"] = bc2 + Pos(bc2.bounding_box().size.X / 2 + 22, 0, 0) * pc2
    out["test6_curve_gauges"] = curve_gauges()
    names = []
    for nm, sh in out.items():
        bb = sh.bounding_box(); sh = Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z) * sh
        export_stl(sh, os.path.join(D_TEST, f"{nm}.stl"), tolerance=0.02, angular_tolerance=0.05)
        b2 = sh.bounding_box(); names.append(f"{nm} ({b2.size.X:.0f}×{b2.size.Y:.0f}×{b2.size.Z:.0f} mm, {sh.volume * 1.27 / 1000:.0f} g)")
    note(); note(f"Fit-test pieces ({os.path.relpath(D_TEST, HERE)}/, already lying flat):")
    for n in names: note("  " + n)
    if "--no-render" not in FLAGS:                  # one picture of them all, as they sit on the bed
        try:
            sys.path.insert(0, HERE); from render import render
            laid, xo = [], 0.0
            for nm in [k for k in out if k != "test6_curve_gauges"]:
                sh = out[nm]; bb = sh.bounding_box()
                laid.append(Pos(xo - bb.min.X, -bb.min.Y, -bb.min.Z) * sh); xo += bb.size.X + 8
            g = out["test6_curve_gauges"]; gb = g.bounding_box()
            laid.append(Pos(-gb.min.X, -gb.max.Y - 12, -gb.min.Z) * g)
            render(laid, os.path.join(PREV_D, "pod_test_pieces.png"), views=((55, -80),), size=(1400, 900),
                   titles=["test pieces as they sit on the bed: screen pocket · ESP32 holder · USB hole · insert/screw/button · recess corner + plate corner; curve gauges below"])
        except Exception as ex:
            note(f"  (test-piece render failed: {ex})")

def curve_gauges():
    """Thin strips with the pod's bottom profile for several radii, lying flat, labelled. Hold each across the column:
    the right one sits with no rocking and no gap in the middle."""
    radii = BT["gauge_radii"]
    half, t, top = W / 2, 2.0, 6.0
    strips, ypos = [], 0.0
    for R in radii:
        sag = 0.0 if R <= 0 else R - math.sqrt(R * R - half * half)
        g = box(-half, half, 0, t, -sag, top)
        if R > 0: g -= Pos(0, 0, -R) * Rot(90, 0, 0) * Cylinder(R, 20)       # concave bottom, like the pod's
        g = Rot(-90, 0, 0) * g                                              # lie flat: the label face up
        label = "flat" if R <= 0 else f"R{R:g}"
        try:
            with BuildSketch() as sk:
                with Locations((-half + 20, top - 3.0)): Text(label, font_size=4.0)
            g += Pos(0, 0, t) * extrude(sk.sketch, 0.6)
        except Exception:                                                   # no font: count the notches instead
            for k in range(radii.index(R) + 1): g -= Pos(-half + 6 + k * 4, top - 1, 0) * Box(1.6, 3, 10)
        bb = g.bounding_box()
        strips.append(Pos(0, ypos - bb.min.Y, -bb.min.Z) * g); ypos += bb.size.Y + 4
    return fuse(strips)

# ── window style samples ────────────────────────────────────────────────────────────────
def window_styles():
    """previews/window_styles.png: a close-up of each window edge option + its cut-through profile."""
    import numpy as np
    import matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    styles = ["chamfer", "fillet", "none", "bezel", "inset"]
    rw = DS["window_d"] / 2
    sys.path.insert(0, HERE); from render import render_images
    fig = plt.figure(figsize=(4.2 * len(styles), 8.2))
    for i, st in enumerate(styles):
        loc = Pos(0, TF, 0) * Rot(90, 0, 0)
        tile = box(-14, 14, 0, TF, rw - 9, rw + 12)                            # the wall just above the window
        cut, add_ = windows(st)
        if add_ is not None: tile += loc * add_
        tile -= loc * cut
        img = render_images([tile], [(20, -62)], [BODY_C], size=(420, 340), fit_box=(-9, 9, -2, TF + 2, rw - 5, rw + 11))[0]
        ax = fig.add_subplot(2, len(styles), i + 1); ax.imshow(img); ax.axis("off"); ax.set_title(f'window_edge = "{st}"', fontsize=13)
        # profile: slice through the window axis
        sec = tile & Pos(0, 0, 0) * Box(0.02, 40, 80, align=(C, C, C))
        ax2 = fig.add_subplot(2, len(styles), len(styles) + i + 1)
        for f in sec.faces():
            if abs(f.normal_at().X) < 0.9 or f.normal_at().X < 0: continue
            for e in f.edges():
                pts = [e.position_at(k / 30) for k in range(31)]
                ax2.plot([-p.Y for p in pts], [p.Z for p in pts], color="k", lw=1.6)
        ax2.axhspan(rw - 6, rw, xmin=0, xmax=1, color=(0.85, 0.9, 1.0), zorder=0)
        ax2.text(-TF / 2, rw - 1.2, "window", ha="center", fontsize=9, color=(0.3, 0.4, 0.6))
        ax2.annotate("front →", (0.4, rw + 5.2), fontsize=9)
        ax2.set_xlim(-TF - 1.5, 2.2); ax2.set_ylim(rw - 2.5, rw + 6); ax2.set_aspect("equal")
        ax2.set_xlabel("mm (front face at 0)"); ax2.grid(alpha=0.3)
        if i == 0: ax2.set_ylabel("mm from window centre")
    fig.suptitle(f"Window edge options (front wall {TF:g} mm, size {DS['window_edge_size']:g} mm) — set displays.window_edge", fontsize=14)
    plt.tight_layout(); plt.savefig(os.path.join(PREV, "window_styles.png"), dpi=100); plt.close(fig)

# ── main ────────────────────────────────────────────────────────────────────────────────
def main():
    m = build()
    body, plate = m["body"], m["plate"]
    report_design(m)
    parts = {"body": body, "plate": plate}
    clamps = []
    if m["clamp"] is not None:
        for i, (cx, cz) in enumerate(CENTERS):
            c = disp_loc(cx, cz) * (Pos(0, 0, -POCKET_D - 1.6) * m["clamp"])
            c = c - body                                   # trim where it would run into the floor / walls
            clamps.append(c); parts[f"clamp{i}"] = c

    note(); note("Fit check (stand-ins for the screens + jumpers, ESP32 + jumpers + USB plug, USB socket, buttons):")
    bad, hw = fit_check(m, parts)
    note("  OK — nothing touches, every screen can be pushed straight in" if not bad else f"  {bad} problem(s) above")
    note(); note("Buttons (clearance behind the plate):"); button_report(m, parts, hw)
    note(); note("Screws:"); screw_report(m)
    note(); note("Printing (overhang steeper than 50° = needs support):")
    a, bed, hgt = printability(body, (-N.X, -N.Y, -N.Z))
    note(f"  body lying on its back (recommended)  {a:6.0f} mm² needs support  ({bed:.0f} mm² on the bed, {hgt:.0f} mm tall)")
    for name, up in (("body upright", (0, 0, 1)), ("body face down", (0, 1, 0))):
        a2, bed2, hgt2 = printability(body, up)
        note(f"  {name:36s}  {a2:6.0f} mm² needs support")
    if INSET:
        a3, bed3, _ = printability(plate, (-N.X, -N.Y, -N.Z))
        note(f"  plate, outside face down (recommended) {a3:5.0f} mm² needs support  (textured sheet: matte outside)")
        note(f"  → the body's {a:.0f} mm² is the plate's seat inside the recess, 3 mm above the bed: Orca 'support on build plate only'"
             f" puts supports there and nowhere else; they're under the plate, so marks don't show")
    elif FLUSH:
        a3, bed3, _ = printability(plate, (N.X, N.Y, N.Z))
        note(f"  plate, inside face down (recommended)  {a3:5.0f} mm² flagged — just the short bridges over the 3 button-nut recesses")
    else:
        a3, bed3, _ = printability(plate, (-N.X, -N.Y, -N.Z))
        note(f"  plate, outside face down (recommended) {a3:5.0f} mm² needs support  (textured sheet gives a matte finish)")
    note(); note("Hardware:"); hardware_list(m)

    import shutil
    for d in (D_PRINT, D_TEST, D_CAD): shutil.rmtree(d, ignore_errors=True); os.makedirs(d)   # no stale files from earlier runs
    os.makedirs(PREV_D, exist_ok=True)
    for name, part in parts.items():
        fn = FILE_NAME.get(name, name)
        export_step(part, os.path.join(D_CAD, f"{fn}.step"))
        export_stl(part, os.path.join(D_CAD, f"{fn}.stl"), tolerance=0.02, angular_tolerance=0.05)
    export_stl(to_print(body), os.path.join(D_PRINT, "body.stl"), tolerance=0.02, angular_tolerance=0.05)
    export_stl(to_print(plate, -N if FLUSH else N), os.path.join(D_PRINT, "back_cover.stl"), tolerance=0.02, angular_tolerance=0.05)
    for name, part in parts.items():                     # printed clamps etc. (already flat) go with the parts to print
        if name not in ("body", "plate"): export_stl(part, os.path.join(D_PRINT, f"{FILE_NAME.get(name, name)}.stl"), tolerance=0.02, angular_tolerance=0.05)
    if "--no-tests" not in FLAGS: fit_tests(m)
    export_step(Compound(children=list(parts.values())), os.path.join(D_CAD, "assembly.step"))
    with open(os.path.join(BASE, "report.txt"), "w") as f: f.write("\n".join(REPORT) + "\n")

    if "--no-render" not in FLAGS:
        try:
            make_previews(m, body, plate, clamps, hw)
            if "--window-styles" in FLAGS: window_styles()
        except Exception as ex:
            note(f"  (preview render failed: {ex})")

# ── previews ────────────────────────────────────────────────────────────────────────────
BODY_C, PLATE_C, CLAMP_C = (0.86, 0.86, 0.84), (0.76, 0.81, 0.90), (0.92, 0.62, 0.30)
HW_C = {"screen": (0.28, 0.48, 0.86), "esp32": (0.27, 0.68, 0.38), "usb_plug": (0.96, 0.76, 0.22),
        "panel_usb": (0.70, 0.40, 0.80), "usb_cable_room": (0.30, 0.30, 0.33), "buttons": (0.88, 0.32, 0.27)}
HW_LABEL = {"screen": "screens + jumpers", "esp32": "ESP32 + jumpers", "usb_plug": "USB-C plug",
            "panel_usb": "USB-C socket", "usb_cable_room": "USB-C cable", "buttons": "buttons + wires"}

def make_previews(m, body, plate, clamps, hw):
    sys.path.insert(0, HERE); from render import render
    hw_names = list(hw); hw_shapes = [hw[k] for k in hw_names]
    key = lambda k: "screen" if k.startswith("screen") else k
    hw_cols = [HW_C.get(key(k), (0.6, 0.6, 0.6)) for k in hw_names]
    legend = [("pod", BODY_C)] + [(HW_LABEL[k], HW_C[k]) for k in dict.fromkeys(key(k) for k in hw_names) if k in HW_LABEL]
    glass = [disp_loc(cx, cz) * (Pos(0, 0, -GLASS_T) * cyl(GLASS_R, GLASS_T)) for (cx, cz) in CENTERS]
    P = lambda n: os.path.join(PREV_D, f"pod_{n}.png")
    render([body, plate] + clamps + glass, P("outside"),
           colors=[BODY_C, BODY_C if WEDGE else PLATE_C] + [CLAMP_C] * len(clamps) + [(0.10, 0.12, 0.18)] * 3,
           views=((14, -62), (22, -118), (30, 118), (24, 62)), titles=["front", "front, from the right", "back", "back, from the left"])
    pulled = Pos(N.X * 28, N.Y * 28, N.Z * 28) * plate                     # plate lifted off along the back
    render([body, pulled] + glass, P("exploded"), colors=[BODY_C, PLATE_C] + [(0.10, 0.12, 0.18)] * 3,
           views=((26, 125), (18, 60)), titles=["back cover lifted off: the whole back opens" if WRAP else ("back plate lifted out of its recess" if INSET else "back plate lifted off"), "from the left"])
    render([body] + clamps + hw_shapes, P("inside"), colors=[BODY_C] + [CLAMP_C] * len(clamps) + hw_cols,
           views=((52, 96), (36, 58), (36, 128)), titles=["plate off, from behind", "from the back left", "from the back right"],
           legend=legend)
    # cut-away through the right screen + right button (over the ESP32), seen from the right
    cut = box(-W, DS["spacing"], -5, D + 10, -20, H + 10)
    sliced = [s & cut for s in [body, plate] + hw_shapes]
    keep = [i for i, s in enumerate(sliced) if s is not None and s.volume > 1e-3]
    render([sliced[i] for i in keep], P("cutaway"), colors=[([BODY_C, PLATE_C] + hw_cols)[i] for i in keep],
           views=((12, 14), (30, 35)), titles=[f"cut through the right screen and button (x = {DS['spacing']:g})", "same, from above"],
           legend=[("pod", BODY_C), ("plate", PLATE_C)] + legend[1:])
    nx, nz = math.degrees(math.asin(N.Z)), 90
    render([plate], P("plate"), colors=[PLATE_C], views=((nx, 90), (-nx, -90)), titles=["outside", "inside (button nut recesses)"], size=(900, 520))

if __name__ == "__main__":
    main()
