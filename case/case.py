"""Heartbeat Sensor case: a wedge-shaped box and a sloped lid. Everything screws together.

    python case.py [--parts]   -> checks fits, writes print/box.stl and print/lid.stl

Coordinates: x across (centred), y from the inside of the rear wall (your end) toward the
radar, z up from the table. Units mm. The top slopes up from the rear to the radar end.

Hardware
  Lid   : 4x M3x8 screws  -> 4x M3 heat-set inserts (OD 4.6, 5.7 long) in the box corners
  ESP32 : 2x M2x5 screws  -> 2x M2 heat-set inserts (OD 3.6, 3 long)   (its holes are 2.0 mm)
  Screen: 4x screws for its standoffs (M2x6 if they are M2), through the two bars under the lid
  Radar : slides down two grooves at the front, no screws (it has no holes)
"""
import math
import os
import sys

from build123d import (Box, Cylinder, Pos, Rot, Location, Plane, export_stl, Align, Axis,
                       RectangleRounded, extrude, chamfer, Text, FontStyle)

HERE = os.path.dirname(os.path.abspath(__file__))

# ---------------------------------------------------------------- box
IW, ID = 56.0, 74.0          # inside width / depth
WALL, FRONT = 2.4, 3.8       # front wall = radar window, lambda/2 at 24 GHz in PLA/PETG
FLOOR, LID = 2.4, 2.4
# Underside of the lid is a plane through two points (y, z): set by the screen over the
# ESP32 jumpers at the rear and by the radar's cable plug at the front.
P_REAR, P_FRONT = (20.0, 34.6), (57.0, 46.2)
TANA = (P_FRONT[1] - P_REAR[1]) / (P_FRONT[0] - P_REAR[0])
A = math.atan(TANA)
SA, CA = math.sin(A), math.cos(A)
NRM = (0.0, -SA, CA)


def zu(y):                   # underside of the lid at y
    return P_REAR[1] + (y - P_REAR[0]) * TANA


def onlid(x, y, n=0.0):
    """Frame on the lid underside above (x, y): local x across, local y up the slope,
    local z along the normal (n > 0 toward the outside)."""
    o = (x, y - n * SA, zu(y) + n * CA)
    return Location(Plane(origin=o, x_dir=(1, 0, 0), z_dir=NRM))


# ---------------------------------------------------------------- fasteners
M3_CLR, M3_INS_D, M3_INS_L = 3.4, 4.0, 6.5
M2_INS_D, M2_INS_L = 3.2, 4.5
BOSS_R = 5.0
BOSSES = [(sx * (IW / 2 - 4.0), y) for sx in (-1, 1) for y in (4.0, ID - 4.0)]

# ---------------------------------------------------------------- ESP32 (chips down, header pins up)
E_W, E_L = 25.4, 61.4
E_Y0 = 0.3                   # USB end of the board, just inside the rear wall
E_Z = FLOOR + 6.0            # underside of the board (battery plug is 4.7 tall)


def esp(X, Y):               # board coords (from its drawing) -> case
    return (E_W / 2 - X, E_Y0 + Y)


E_SCREW = [(1.8, 59.6), (23.6, 59.6)]        # far end: posts with inserts
E_REST = [(1.8, 9.6), (23.6, 9.45)]          # USB end: slim rests (RST/BOOT sit 1.65 mm away)
E_PORTS_X = [6.33, 19.08]

# ---------------------------------------------------------------- screen (faces out through the lid)
L_PCB = (50.3, 37.0)
L_CY = 36.0                                  # y of the PCB centre
L_HOLES = [(sx * 21.75, sy * 15.1) for sx in (-1, 1) for sy in (-1, 1)]
L_ACTIVE = (1.9, -0.25, 40.8, 30.6)          # centre offset, size
L_STACK = 4.1                                # glass front -> PCB back
L_STANDOFF = 6.0                             # PCB back -> standoff tip (measure yours)
N_GLASS = -0.3
N_TIP = N_GLASS - L_STACK - L_STANDOFF
SHIM = 0.5                                   # M2 washers between standoff and bar
BAR_T, BAR_W = 3.0, 6.0
N_BAR = N_TIP - SHIM                         # top of the bars
SCR_CLR = 2.9


def lid_at(u, v, n=0.0):     # frame in screen coords (u across, v up the slope from PCB centre)
    return onlid(u, L_CY + v * CA, n)


# ---------------------------------------------------------------- radar (antennas forward, socket end up)
R_W, R_L, R_T = 15.0, 44.0, 1.6
R_FACE = ID - 6.2                            # antenna face, lambda/2 air gap to the front wall
GROOVE = 1.8

BTN = (15.5, 27.0)                           # (u, v): 4 mm hole + pocket for a 6x6x7 tactile switch

# ---------------------------------------------------------------- looks
CORNER_R = 7.0
OX0, OX1, OY0, OY1 = -IW / 2 - WALL, IW / 2 + WALL, -WALL, ID + FRONT
ENGRAVE = 0.6


def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))


def zcyl(x, y, z0, z1, r):
    return Pos(x, y, z0) * Cylinder(r, z1 - z0, align=(Align.CENTER, Align.CENTER, Align.MIN))


def ncyl(loc, n0, n1, r):    # cylinder along the lid normal
    return loc * Pos(0, 0, n0) * Cylinder(r, n1 - n0, align=(Align.CENTER, Align.CENTER, Align.MIN))


def nbox(loc, u0, u1, v0, v1, n0, n1):
    return loc * box(u0, u1, v0, v1, n0, n1)


def footprint(z0, z1):
    return Pos((OX0 + OX1) / 2, (OY0 + OY1) / 2, z0) * extrude(
        RectangleRounded(OX1 - OX0, OY1 - OY0, CORNER_R), z1 - z0)


def above(n=0.0):            # half-space above the lid underside (+n)
    return onlid(0, 40, n) * Box(1000, 1000, 1000, align=(Align.CENTER, Align.CENTER, Align.MIN))


def seg(p0, p1, n0, n1, w, loc):
    (x0, y0), (x1, y1) = p0, p1
    ln = math.hypot(x1 - x0, y1 - y0)
    a = math.degrees(math.atan2(y1 - y0, x1 - x0))
    s = Pos((x0 + x1) / 2, (y0 + y1) / 2, (n0 + n1) / 2) * Rot(0, 0, a) * Box(ln, w, n1 - n0)
    for x, y in (p0, p1):
        s += Pos(x, y, n0) * Cylinder(w / 2, n1 - n0, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return loc * s


def polyline(pts, n0, n1, w, loc):
    out = None
    for a, b in zip(pts, pts[1:]):
        g = seg(a, b, n0, n1, w, loc)
        out = g if out is None else out + g
    return out


def side_cut(s, pts, depth):
    """Shallow cut in the side wall (x = s * OX1): pts are (y, z) of a polygon."""
    from build123d import Polygon
    face = Plane.YZ * Polygon(*pts, align=None)
    return Pos(s * OX1 - (depth if s > 0 else -depth), 0, 0) * extrude(face, 5 * s) \
        if False else Pos(s * (OX1 - depth), 0, 0) * extrude(face, s * (depth + 2))


# ============================================================================ box
def make_box():
    b = footprint(0, 120)
    b = chamfer(b.edges().group_by(Axis.Z)[0], 0.8)
    b -= Pos(0, ID / 2, FLOOR) * Box(IW, ID, 200, align=(Align.CENTER, Align.CENTER, Align.MIN))
    for x, y in BOSSES:                                   # lid bosses, inserts along the normal
        b += zcyl(x, y, 0, 120, BOSS_R) & footprint(0, 120)
    for X, Y in E_SCREW:                                  # ESP32 posts
        x, y = esp(X, Y)
        b += zcyl(x, y, 1, E_Z, 3.0)
        b -= zcyl(x, y, E_Z - M2_INS_L, E_Z + 1, M2_INS_D / 2)
    for X, Y in E_REST:
        x, y = esp(X, Y)
        b += zcyl(x, y, 1, E_Z, 1.4)
    for s in (-1, 1):                                     # radar grooves
        b += box(s * (R_W / 2 - 1.0), s * (R_W / 2 + 3.0), R_FACE - R_T - 3.0, ID + 0.01, FLOOR - 0.01, FLOOR + R_L)
        b -= box(s * (R_W / 2 - 1.01), s * (R_W / 2 + 0.3), R_FACE - GROOVE - 0.1, R_FACE + 0.1, FLOOR, FLOOR + R_L + 1)
    b -= above()                                          # cut the wedge
    for x, y in BOSSES:
        b -= ncyl(onlid(x, y), -M3_INS_L, 5, M3_INS_D / 2)
    # USB-C opening in the rear wall, chamfered
    zt = E_Z + 1.6 + 1.5
    b -= box(-11.5, 11.5, -WALL - 1, 1, FLOOR + 1.5, zt)
    b -= box(-12.3, 12.3, OY0 - 1, OY0 + 0.8, FLOOR + 0.7, zt + 0.8)
    # ---- looks
    for s in (-1, 1):
        # grip: vertical grooves along each side, top end following the slope
        y = 9.0
        while y + 1.4 <= ID - 5.0:
            ya, yb = y, y + 1.4
            b -= side_cut(s, [(ya, 5.0), (yb, 5.0), (yb, zu(yb) - 7.5), (ya, zu(ya) - 7.5)], 0.8)
            y += 3.2
        # speed lines parallel to the top
        for k in range(3):
            d = 3.0 + k * 1.6
            ya, yb = 6.0, ID - 2.0
            b -= side_cut(s, [(ya, zu(ya) - d - 0.5), (yb, zu(yb) - d - 0.5),
                              (yb, zu(yb) - d + 0.5), (ya, zu(ya) - d + 0.5)], 0.5)
    # radar window frame on the front face
    fx, fz0, fz1 = 11.0, FLOOR + 2.0, FLOOR + R_L + 0.5
    for x0, x1, z0, z1 in ((-fx, fx, fz0, fz0 + 1.0), (-fx, fx, fz1 - 1.0, fz1),
                           (-fx, -fx + 1.0, fz0, fz1), (fx - 1.0, fx, fz0, fz1)):
        b -= box(x0, x1, OY1 - ENGRAVE, OY1 + 1, z0, z1)
    for k in range(4):                                    # range ticks beside the frame
        z = fz0 + 6 + k * 9
        for s in (-1, 1):
            b -= box(s * (fx + 2.0), s * (fx + 5.5 - (k % 2) * 1.5), OY1 - ENGRAVE, OY1 + 1, z, z + 0.8)
    return b


# ============================================================================ lid
def make_lid():
    l = (footprint(-50, 150) & above()) - above(LID)
    try:
        top = l.faces().sort_by(Axis((0, 0, 0), NRM))[-1]
        l = chamfer(top.edges(), 1.0)
    except Exception:
        pass
    for x, y in BOSSES:
        l -= ncyl(onlid(x, y), -1, LID + 1, M3_CLR / 2)
    c0 = lid_at(0, 0)
    cx, cy, w, h = L_ACTIVE
    l -= nbox(c0, cx - w / 2 - 0.25, cx + w / 2 + 0.25, cy - h / 2 - 0.25, cy + h / 2 + 0.25, -1, LID + 1)
    l -= nbox(c0, cx - w / 2 - 1.25, cx + w / 2 + 1.25, cy - h / 2 - 1.25, cy + h / 2 + 1.25, LID - 1.0, LID + 1)
    # screen bars: two bars under the standoffs, each on two legs just past the PCB ends
    hv = L_PCB[1] / 2
    for su in (-1, 1):
        u = su * 21.75
        l += nbox(c0, u - BAR_W / 2, u + BAR_W / 2, -hv - 4.0, hv + 4.0, N_BAR - BAR_T, N_BAR)
        for sv in (-1, 1):
            l += nbox(c0, u - BAR_W / 2, u + BAR_W / 2, sv * (hv + 0.5), sv * (hv + 4.0), N_BAR - BAR_T, 0.01)
        for sv in (-1, 1):
            l -= ncyl(lid_at(u, sv * 15.1), N_BAR - BAR_T - 1, N_BAR + 1, SCR_CLR / 2)
    # button
    bl = lid_at(*BTN)
    l += nbox(bl, -4.4, 4.4, -4.4, 4.4, -3.6, 0.01)
    l -= nbox(bl, -3.15, 3.15, -3.15, 3.15, -4, 0)
    l -= nbox(bl, -1.5, 1.5, -5, 5, -4, -1.5)
    l -= ncyl(bl, -1, LID + 1, 2.0)
    l -= ncyl(bl, LID - 0.8, LID + 1, 3.2)
    # ---- looks (engraved into the top)
    e0, e1 = LID - ENGRAVE, LID + 1
    gx, gy = w / 2 + 3.5, h / 2 + 3.5
    for sx in (-1, 1):                                   # HUD brackets round the window
        for sy in (-1, 1):
            c = (cx + sx * gx, cy + sy * gy)
            l -= polyline([(c[0] - sx * 6, c[1]), c, (c[0], c[1] - sy * 6)], e0, e1, 0.8, c0)
    ty = cy + gy + 4.5                                   # heartbeat trace
    l -= polyline([(-25, ty), (-15, ty), (-12, ty + 4), (-9, ty - 6), (-6, ty + 2), (-4, ty), (7, ty)],
                  e0, e1, 0.8, c0)
    l -= c0 * Pos(-9, ty + 9.0, e0) * extrude(Text("HBS-1", font_size=6.5, font_style=FontStyle.BOLD), 2)
    vy = cy - gy - 6.0                                   # chevrons pointing at the radar
    for k in range(3):
        y = vy - k * 4.0
        l -= polyline([(-5, y - 3), (0, y), (5, y - 3)], e0, e1, 1.0, c0)
    return l


# ============================================================================ checks
def envelopes():
    e = {}
    x0, _ = esp(E_W, 0)
    x1, _ = esp(0, 0)
    e["esp_pcb"] = box(x0, x1, E_Y0, E_Y0 + E_L, E_Z, E_Z + 1.6)
    bx0, by0 = esp(16.52, 8.99)
    bx1, by1 = esp(8.87, 13.2)
    e["esp_battplug"] = box(bx0, bx1, by0, by1, E_Z - 4.7, E_Z)
    for X in (1.27, 24.13):
        x, _ = esp(X, 0)
        e[f"jumpers_{X}"] = box(x - 1.3, x + 1.3, E_Y0 + 13.2, E_Y0 + 54.0, E_Z + 1.6, E_Z + 1.6 + 16.5)
    for X in E_PORTS_X:
        x, _ = esp(X, 0)
        e[f"usb_{X}"] = box(x - 4.5, x + 4.5, E_Y0 - 1.0, E_Y0 + 7.5, E_Z - 3.3, E_Z)
    c0 = lid_at(0, 0)
    hu, hv = L_PCB[0] / 2, L_PCB[1] / 2
    e["lcd"] = nbox(c0, -hu, hu, -hv, hv, N_GLASS - L_STACK, N_GLASS)
    e["lcd_backparts"] = nbox(c0, -hu + 6, hu - 6, -hv + 3, hv - 3, N_GLASS - L_STACK - 3.0, N_GLASS - L_STACK)
    for hx, hy in L_HOLES:
        e[f"lcd_standoff{hx}{hy}"] = ncyl(lid_at(hx, hy), N_TIP, N_GLASS - L_STACK, 2.0)
    e["radar"] = box(-R_W / 2, R_W / 2, R_FACE - R_T, R_FACE, FLOOR + 0.1, FLOOR + R_L)
    e["radar_backparts"] = box(-R_W / 2 + 1.2, R_W / 2 - 1.2, R_FACE - R_T - 3.0, R_FACE - R_T, FLOOR + 1, FLOOR + R_L)
    e["radar_plug"] = box(-4, 4, R_FACE - R_T - 9.0, R_FACE - R_T, FLOOR + R_L - 7, FLOOR + R_L - 1)
    e["switch"] = nbox(lid_at(*BTN), -3, 3, -3, 3, -3.5, 0)
    return e


def vol(s):
    try:
        return s.volume
    except Exception:
        return 0.0


def check(b, l, env):
    probs = []
    for k, s in env.items():
        for name, part in (("box", b), ("lid", l)):
            if k == "switch" and name == "lid":
                continue
            v = vol(s & part)
            if v > 0.05:
                probs.append(f"{k} hits {name}: {v:.2f} mm3")
    keys = list(env)
    for i, a in enumerate(keys):
        for c in keys[i + 1:]:
            if a[:4] == c[:4]:
                continue
            v = vol(env[a] & env[c])
            if v > 0.05:
                probs.append(f"{a} hits {c}: {v:.2f} mm3")
    if vol(b & l) > 0.05:
        probs.append(f"box and lid overlap: {vol(b & l):.2f}")
    for x, y in BOSSES:                                   # lid screw: clear through the lid, into the insert
        if vol(ncyl(onlid(x, y), -6, LID + 1, 1.4) & l) > 0.05:
            probs.append(f"lid screw blocked at {x},{y}")
        if vol(ncyl(onlid(x, y), -M3_INS_L, -0.5, M3_INS_D / 2 + 1.2) - ncyl(onlid(x, y), -9, 1, M3_INS_D / 2) - b) > 0.5:
            probs.append(f"insert boss too thin at {x},{y}")
    for hx, hy in L_HOLES:                                # screen screws: head side open
        if vol(ncyl(lid_at(hx, hy), N_BAR - BAR_T - 8, N_BAR - BAR_T, 2.2) & (b + l)) > 0.05:
            probs.append(f"no room for screen screw head at {hx},{hy}")
    # the screen slides in sideways under the bars (lid upside down), then screws to them
    c0 = lid_at(0, 0)
    hu, hv = L_PCB[0] / 2, L_PCB[1] / 2
    sweep = nbox(c0, -hu, hu + 70, -hv, hv, N_GLASS - L_STACK, N_GLASS)
    for hx, hy in L_HOLES:
        sweep += nbox(c0, hx - 2.0, hx + 70, hy - 2.0, hy + 2.0, N_TIP, N_GLASS - L_STACK)
    v = vol(sweep & l)
    if v > 0.05:
        probs.append(f"screen can't slide in under the bars: {v:.2f}")
    if vol(box(-R_W / 2 + 1.1, R_W / 2 - 1.1, R_FACE + 0.05, ID - 0.01, FLOOR + 1, FLOOR + R_L) & b) > 0.05:
        probs.append("something in front of the radar antennas")
    if vol(box(-R_W / 2, R_W / 2, R_FACE - R_T, R_FACE, FLOOR + 0.1, 200) & b) > 0.05:
        probs.append("radar can't slide in")
    for name, part in (("box", b), ("lid", l)):
        if len(part.solids()) != 1 or not part.is_valid:
            probs.append(f"{name} is not one valid solid")
    if b.bounding_box().min.Z < -0.01 or l.bounding_box().min.Z < 0:
        probs.append("something below the table")
    return probs


def lid_print(l):
    """Lid top face down on the bed."""
    o = onlid(0, 40, LID)
    flat = o.inverse() * l
    return Rot(180, 0, 0) * flat


if __name__ == "__main__":
    b, l = make_box(), make_lid()
    probs = check(b, l, envelopes())
    print("checks:", "all clear" if not probs else "\n  " + "\n  ".join(probs))
    os.makedirs(os.path.join(HERE, "print"), exist_ok=True)
    export_stl(b, os.path.join(HERE, "print", "box.stl"))
    lp = lid_print(l)
    lp = Pos(0, 0, -lp.bounding_box().min.Z) * lp
    export_stl(lp, os.path.join(HERE, "print", "lid.stl"))
    if "--parts" in sys.argv:
        os.makedirs(os.path.join(HERE, "out"), exist_ok=True)
        export_stl(b, os.path.join(HERE, "out", "box.stl"))
        export_stl(l, os.path.join(HERE, "out", "lid.stl"))
        comp = None
        for s in envelopes().values():
            comp = s if comp is None else comp + s
        export_stl(comp, os.path.join(HERE, "out", "parts.stl"))
    bb = (b + l).bounding_box()
    print(f"outside {bb.size.X:.1f} x {bb.size.Y:.1f}, {zu(OY0) + LID / CA:.1f} tall at the rear, "
          f"{zu(OY1) + LID / CA:.1f} at the front; slope {math.degrees(A):.1f} deg; lid print height "
          f"{lp.bounding_box().size.Z:.1f}")
