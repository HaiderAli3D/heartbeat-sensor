"""Product renders of the Heartbeat Sensor for the docs (Blender 5, Cycles).

    blender -b --factory-startup -P case/render.py -- [shot ...] [--draft] [--out DIR]

Shots: hero front rear exploded step-1 .. step-7 social (default: all). They are written to
docs/images/. Uses case/out/box.stl and lid.stl (from `python case.py --parts`) and
docs/images/screen-contact.png (from tools/make_images.py). The modules are simplified models
placed with the same numbers as case.py; wires are left out.

Units are mm. Same axes as case.py: x across, y from your end toward the radar, z up.
"""
import json
import math
import os
import sys

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)

# ------------------------------------------------------------ numbers from case.py
IW, ID, WALL, FRONT, FLOOR, LID = 56.0, 74.0, 2.4, 3.8, 2.4, 2.4
P_REAR, P_FRONT = (20.0, 34.6), (57.0, 46.2)
TANA = (P_FRONT[1] - P_REAR[1]) / (P_FRONT[0] - P_REAR[0])
A = math.atan(TANA)
SA, CA = math.sin(A), math.cos(A)
BOSSES = [(sx * (IW / 2 - 4.0), y) for sx in (-1, 1) for y in (4.0, ID - 4.0)]
E_Y0, E_Z = 0.3, FLOOR + 6.0
E_SCREW = [(10.9, 59.9), (-10.9, 59.9)]
L_CY = 36.0
L_HOLES = [(sx * 21.75, sy * 15.1) for sx in (-1, 1) for sy in (-1, 1)]
L_ACTIVE = (1.9, -0.25, 40.8, 30.6)
N_GLASS, L_STACK = -0.3, 4.1
N_TIP = N_GLASS - L_STACK - 6.0
N_BARBOT = N_TIP - 0.5 - 3.0
R_FACE = ID - 6.2
BTN = (15.5, 27.0)


def zu(y):
    return P_REAR[1] + (y - P_REAR[0]) * TANA


def onlid(x, y, n=0.0):
    """Frame on the lid underside: local x across, y up the slope, z outward."""
    m = Matrix(((1, 0, 0, x), (0, CA, -SA, y - n * SA), (0, SA, CA, zu(y) + n * CA), (0, 0, 0, 1)))
    return m


def lid_at(u, v, n=0.0):
    return onlid(u, L_CY + v * CA, n)


# ------------------------------------------------------------ materials
def material(name, color, rough=0.5, metal=0.0, bevel=0.0, layers=None, emit=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*color, 1)
        b.inputs["Emission Strength"].default_value = emit
    normal = None
    if bevel:
        bv = nt.nodes.new("ShaderNodeBevel")
        bv.samples = 8
        bv.inputs["Radius"].default_value = bevel
        normal = bv.outputs[0]
    if layers:                       # faint printed layer lines plus filament grain
        tc = nt.nodes.new("ShaderNodeTexCoord")
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        dot.inputs[1].default_value = layers
        nt.links.new(tc.outputs["Object"], dot.inputs[0])
        sine = nt.nodes.new("ShaderNodeMath")
        sine.operation = "SINE"
        mul = nt.nodes.new("ShaderNodeMath")
        mul.operation = "MULTIPLY"
        mul.inputs[1].default_value = 2 * math.pi / 0.28
        nt.links.new(dot.outputs["Value"], mul.inputs[0])
        nt.links.new(mul.outputs[0], sine.inputs[0])
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 3.0
        nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
        add = nt.nodes.new("ShaderNodeMath")
        add.operation = "MULTIPLY_ADD"
        add.inputs[1].default_value = 0.35
        nt.links.new(sine.outputs[0], add.inputs[0])
        nt.links.new(noise.outputs[0], add.inputs[2])
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.22
        bump.inputs["Distance"].default_value = 0.05
        nt.links.new(add.outputs[0], bump.inputs["Height"])
        if normal:
            nt.links.new(normal, bump.inputs["Normal"])
        normal = bump.outputs[0]
    if normal:
        nt.links.new(normal, b.inputs["Normal"])
    return m


def screen_material():
    m = bpy.data.materials.new("screen")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (0.004, 0.004, 0.004, 1)
    b.inputs["Roughness"].default_value = 0.22
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = bpy.data.images.load(os.path.join(REPO, "docs", "images", "screen-contact.png"))
    nt.links.new(t.outputs[0], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 2.2
    return m


# ------------------------------------------------------------ geometry helpers
ALL = []


def obj(name, mesh, mat, group):
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    if mat:
        mesh.materials.append(mat)
    group.append(o)
    ALL.append(o)
    return o


def box(name, x0, x1, y0, y1, z0, z1, mat, group, frame=None, bev=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bmesh.ops.transform(bm, verts=bm.verts, matrix=Matrix.Translation(
        ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)) @ Matrix.Diagonal((abs(x1 - x0), abs(y1 - y0), abs(z1 - z0), 1)))
    if bev:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bev, segments=3, affect="EDGES", profile=0.5)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = obj(name, me, mat, group)
    if frame:
        o.matrix_world = frame
    return o


def lathe(name, prof, mat, group, frame, seg=48, teeth=0):
    """Closed (r, z) profile spun round local z. teeth > 0 knurls the outermost radius."""
    rmax = max(r for r, _ in prof)
    vs, fs = [], []
    n = len(prof)
    for i in range(seg):
        a = 2 * math.pi * i / seg
        for r, z in prof:
            k = 0.93 if teeth and r > rmax - 1e-6 and i % 2 else 1.0
            vs.append((r * k * math.cos(a), r * k * math.sin(a), z))
    for i in range(seg):
        j = (i + 1) % seg
        for p in range(n):
            q = (p + 1) % n
            fs.append((i * n + p, j * n + p, j * n + q, i * n + q))
    me = bpy.data.meshes.new(name)
    me.from_pydata(vs, [], fs)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = obj(name, me, mat, group)
    o.matrix_world = frame
    smooth(o)
    return o


def smooth(o, deg=30):
    me = o.data
    for p in me.polygons:
        p.use_smooth = True
    me.set_sharp_from_angle(angle=math.radians(deg))


def stl(name, mat, group):
    bpy.ops.wm.stl_import(filepath=os.path.join(HERE, "out", name + ".stl"))
    o = bpy.context.object
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-3)
    bm.to_mesh(o.data)
    bm.free()
    smooth(o, 25)
    o.data.materials.clear()
    o.data.materials.append(mat)
    group.append(o)
    ALL.append(o)
    return o


def text(s, size, mat, group, frame, align="LEFT"):
    c = bpy.data.curves.new(s, "FONT")
    c.body, c.size, c.align_x, c.align_y = s, size, align, "CENTER"
    c.extrude = 0.01
    c.materials.append(mat)
    o = bpy.data.objects.new(s, c)
    bpy.context.scene.collection.objects.link(o)
    o.matrix_world = frame
    group.append(o)
    ALL.append(o)
    return o


def T(x, y, z):
    return Matrix.Translation((x, y, z))


def screw(name, frame, d, length, group, mat, head_r, head_h):
    """Button-head hex screw. Local z=0 is the underside of the head, head toward +z."""
    r, hr = d / 2, head_r * 0.42
    lathe(name, [(0, -length), (r * .8, -length), (r, -length + .4), (r, 0), (head_r, 0), (head_r, head_h * .25),
                 (head_r * .85, head_h * .75), (head_r * .6, head_h), (hr, head_h)] +
          [(hr, head_h * .35), (0, head_h * .35)], mat, group, frame, seg=48)


def tube(name, frame, ro, ri, length, group, mat):
    """Knurled insert, top at local z=0."""
    w = length * .4
    lathe(name, [(ri, 0), (ro * .9, 0), (ro, -.3), (ro, -w), (ro * .86, -w), (ro * .86, -length + w), (ro, -length + w),
                 (ro * .9, -length), (ri, -length)], mat, group, frame, seg=56, teeth=1)


def arrow(p0, p1, mat, group, r=0.9):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    L = d.length
    q = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    lathe("arrow", [(0, 0), (r, 0), (r, L - 5 * r), (r * 2.6, L - 5 * r), (0, L)], mat, group, Matrix.Translation(p0) @ q)


# ------------------------------------------------------------ the parts
def build():
    M = dict(
        body=material("body", (0.012, 0.012, 0.013), .48, bevel=.35, layers=(0, 0, 1)),
        lid=material("lid", (0.115, 0.12, 0.128), .5, bevel=.3, layers=(0, -SA, CA)),
        brass=material("brass", (0.83, 0.56, 0.22), .28, 1),
        steel=material("steel", (0.75, 0.76, 0.78), .22, 1),
        pcbk=material("pcb black", (0.012, 0.014, 0.018), .38, bevel=.1),
        pcbb=material("pcb blue", (0.008, 0.06, 0.2), .35, bevel=.1),
        plastic=material("black plastic", (0.02, 0.02, 0.02), .4, bevel=.1),
        white=material("connector", (0.75, 0.71, 0.6), .5, bevel=.15),
        silk=material("silk", (0.85, 0.85, 0.85), .6),
        chip=material("chip", (0.018, 0.018, 0.02), .32, bevel=.08),
        gold=material("gold", (0.9, 0.65, 0.3), .3, 1),
        green=material("terminal", (0.02, 0.22, 0.07), .45, bevel=.15),
        cone=material("cone", (0.03, 0.03, 0.032), .75),
        glass=material("lcd glass", (0.004, 0.004, 0.005), .08),
        orange=material("arrow", (0.9, 0.12, 0.004), .45, emit=.22),
        screen=screen_material())
    G = {k: [] for k in ("box", "lid", "ins3", "ins2", "scr3", "scr2", "esp", "radar", "lcd", "lcdscr", "button",
                         "amp", "speaker")}
    stl("box", M["body"], G["box"])
    stl("lid", M["lid"], G["lid"])
    for i, (x, y) in enumerate(BOSSES):
        tube(f"ins3{i}", onlid(x, y, .06), 2.3, 1.45, 5.7, G["ins3"], M["brass"])
        screw(f"scr3{i}", onlid(x, y, LID), 3, 8, G["scr3"], M["steel"], 2.85, 1.7)
    for i, (x, y) in enumerate(E_SCREW):
        tube(f"ins2{i}", T(x, y, E_Z - .02), 1.75, .95, 3, G["ins2"], M["brass"])
        screw(f"scr2{i}", T(x, y, E_Z + 1.6), 1.9, 5, G["scr2"], M["steel"], 1.9, 1.2)

    # ESP32 board, chips down, header pins up
    g, z = G["esp"], E_Z
    box("esp pcb", -12.7, 12.7, E_Y0, E_Y0 + 61.4, z, z + 1.6, M["pcbk"], g)
    box("module", -9, 9, 36.0, 55.0, z - 3.1, z, M["steel"], g, bev=.3)
    for x in (-6.38, 6.38):
        box("usb-c", x - 4.47, x + 4.47, E_Y0 - 1.0, E_Y0 + 6.4, z - 3.26, z - .02, M["steel"], g, bev=1.2)
        box("usb hole", x - 3.6, x + 3.6, E_Y0 - 1.03, E_Y0, z - 2.5, z - .78, M["chip"], g, bev=.6)
        box("usb tongue", x - 2.9, x + 2.9, E_Y0 - 1.05, E_Y0, z - 1.95, z - 1.33, M["plastic"], g)
    left = ["GND", "TXD", "RXD", "IO24", "IO23", "IO15", "IO27", "IO4", "IO5", "NC", "IO28", "GND", "IO14", "IO13", "GND", "VBAT"]
    right = ["3V3", "RST", "IO2", "IO3", "IO0", "IO1", "IO6", "IO7", "IO8", "IO9", "IO10", "IO26", "IO25", "5V", "GND", "VBAT"]
    for s, names in ((-1, left), (1, right)):
        yf = E_Y0 + 52.64
        box("hdr", s * 11.43 - 1.25, s * 11.43 + 1.25, yf - 15 * 2.54 - 1.27, yf + 1.27, z + 1.6, z + 4.1, M["plastic"], g)
        for i, nm in enumerate(names):
            y = yf - i * 2.54
            box("pin", s * 11.43 - .32, s * 11.43 + .32, y - .32, y + .32, z + 4.1, z + 10.1, M["gold"], g)
            text(nm, 1.35, M["silk"], g, T(s * 9.7, y, z + 1.62), "LEFT" if s < 0 else "RIGHT")
    text("ESP32-C5", 3.2, M["silk"], g, T(1.2, 32, z + 1.62) @ Matrix.Rotation(math.pi / 2, 4, "Z"), "CENTER")

    # LD2450, antennas toward the front wall, connector up
    g, yb = G["radar"], R_FACE - 1.6
    box("radar pcb", -7.5, 7.5, yb, R_FACE, FLOOR + .1, FLOOR + 44, M["pcbb"], g)
    for col in (-4.6, 0, 4.6):
        for k in range(4):
            zz = FLOOR + 9 + k * 7.2
            box("patch", col - 1.5, col + 1.5, R_FACE, R_FACE + .05, zz, zz + 3.2, M["gold"], g)
        box("feed", col - .15, col + .15, R_FACE, R_FACE + .04, FLOOR + 7, FLOOR + 33, M["gold"], g)
    zt = FLOOR + 44
    box("radar conn", -4.2, 4.2, yb - 3.6, yb, zt - 7, zt - 1, M["white"], g)
    box("radar conn slot", -3.3, 3.3, yb - 2.9, yb - .8, zt - 1.2, zt - .98, M["plastic"], g)
    box("radar ic", -2.5, 2.5, yb - .9, yb, zt - 17, zt - 12, M["chip"], g)
    box("radar mcu", -3.5, 1.5, yb - .9, yb, zt - 25, zt - 20.5, M["chip"], g)
    for x, zz in ((4.5, -11), (4.5, -15), (4.4, -21), (-5, -13), (4.2, -25), (-5, -19)):
        box("smd", x - .5, x + .5, yb - .5, yb, zt + zz - .8, zt + zz + .8, M["white"], g)
    box("radar hdr", -5.08, 5.08, yb - 2.5, yb, FLOOR + 5, FLOOR + 10, M["plastic"], g)

    # 2.0" LCD, facing out through the lid window
    g, c0 = G["lcd"], lid_at(0, 0)
    cx, cy, w, h = L_ACTIVE
    nb = N_GLASS - L_STACK
    box("lcd pcb", -25.15, 25.15, -18.5, 18.5, nb, nb + 1.6, M["pcbk"], g, c0)
    box("lcd panel", max(-24.4, cx - 23.0), min(24.9, cx + 22.6), -17.6, 17.4, nb + 1.6, N_GLASS, M["glass"], g, c0)
    me = bpy.data.meshes.new("active")
    me.from_pydata([(cx - w / 2, cy - h / 2, 0), (cx + w / 2, cy - h / 2, 0), (cx + w / 2, cy + h / 2, 0),
                    (cx - w / 2, cy + h / 2, 0)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new()
    for i, t in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
        uv.data[i].uv = t
    obj("active", me, M["screen"], g).matrix_world = c0 @ T(0, 0, N_GLASS + .03)
    # as in docs/images/photo-inside.jpg: pin row by the button-side bar, cable socket at the USB end
    box("lcd conn", -8, 12, -18, -12.5, nb - 4, nb, M["white"], g, c0)
    for k in range(8):
        v = (k - 3.5) * 2.54
        box("lcd pin", 15.7, 16.3, v - .3, v + .3, nb - 2.4, nb, M["steel"], g, c0)
    box("lcd ic", -8, -2, -4, 3, nb - .9, nb, M["chip"], g, c0)
    text("VCC GND DIN SCK CS RST DC BL", 1.1, M["silk"], g, c0 @ T(13.2, 0, nb - .02) @
         Matrix.Rotation(math.pi, 4, "Y") @ Matrix.Rotation(math.pi / 2, 4, "Z"), "CENTER")
    for i, (u, v) in enumerate(L_HOLES):
        lathe(f"standoff{i}", [(1.0, 0), (2.0, 0), (2.0, 6), (1.0, 6)], M["brass"], g, lid_at(u, v, N_TIP), seg=6)
        screw(f"lcdscr{i}", lid_at(u, v, N_BARBOT) @ Matrix.Rotation(math.pi, 4, "X"), 2, 6, G["lcdscr"], M["steel"], 1.9, 1.2)

    # button
    f = lid_at(*BTN)
    box("switch", -3, 3, -3, 3, -3.5, -.05, M["plastic"], G["button"], f, bev=.15)
    lathe("plunger", [(0, -.05), (1.75, -.05), (1.75, 3.2), (1.5, 3.5), (0, 3.5)], M["plastic"], G["button"], f)

    # Amp and speaker: loose in the free space either side of the board, on edge against the walls.
    g, x0 = G["amp"], 24.6
    box("amp pcb", x0, x0 + 1.6, 33, 52, FLOOR + .3, FLOOR + 18.1, M["pcbb"], g)
    box("amp ic", x0 - .8, x0, 41, 44, FLOOR + 8, FLOOR + 11, M["chip"], g)
    box("amp term", x0 - 7, x0, 38.5, 46.5, FLOOR + 11.6, FLOOR + 17.6, M["green"], g)
    for k in range(7):
        y = 42.5 + (k - 3) * 2.54
        box("amp pin", x0 - 6, x0, y - .32, y + .32, FLOOR + 1.6, FLOOR + 2.24, M["gold"], g)
    f = T(-26.4, 42.5, FLOOR + 10.4) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    lathe("spk frame", [(0, 0), (6, 0), (6.4, 1.6), (10, 2.4), (10, 4.0), (8.8, 4.2), (8.4, 3.6), (0, 3.6)], M["steel"], G["speaker"], f)
    lathe("spk cone", [(0, 3.62), (8.4, 3.62), (7.6, 4.2), (4.2, 3.7), (3.6, 4.4), (0, 5.0)], M["cone"], G["speaker"], f)
    return M, G


def check_loose(G):
    """The amp and speaker must not touch anything (they aren't in case.py's own checks)."""
    bpy.context.view_layer.update()

    def tree(o):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.transform(o.matrix_world)
        t = BVHTree.FromBMesh(bm)
        bm.free()
        return t
    bad = []
    others = [(o.name, tree(o)) for k, v in G.items() if k not in ("amp", "speaker") for o in v if o.type == "MESH"]
    for k in ("amp", "speaker"):
        for o in G[k]:
            t = tree(o)
            bad += [f"{o.name} hits {n}" for n, u in others if t.overlap(u)]
    print("amp/speaker fit:", "clear" if not bad else bad)
    if bad:
        raise SystemExit(1)


# ------------------------------------------------------------ studio
def area(name, loc, target, size, power, color=(1, 1, 1)):
    d = bpy.data.lights.new(name, "AREA")
    d.shape, d.size, d.size_y, d.energy, d.color = "RECTANGLE", size[0], size[1], power, color
    o = bpy.data.objects.new(name, d)
    bpy.context.scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def studio():
    sc = bpy.context.scene
    w = bpy.data.worlds.new("w")
    sc.world = w
    w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.5, 0.55, 0.62, 1)
    bg.inputs[1].default_value = .12
    me = bpy.data.meshes.new("floor")
    me.from_pydata([(-6000, -6000, 0), (6000, -6000, 0), (6000, 6000, 0), (-6000, 6000, 0)], [], [(0, 1, 2, 3)])
    fl = bpy.data.objects.new("floor", me)
    sc.collection.objects.link(fl)
    me.materials.append(material("floor", (0.042, 0.045, 0.05), .5))
    return fl


def aim(yaw, elev, dist, target, lens=85, res=(1600, 1000), inside=False, fill=1.0):
    """yaw 0 looks from your end (rear) toward the radar; positive swings to the right.
    inside: stronger top light, for shots into the open box."""
    sc = bpy.context.scene
    cam = sc.camera
    if not cam:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        sc.collection.objects.link(cam)
        sc.camera = cam
    a, e, t = math.radians(yaw), math.radians(elev), Vector(target)
    cam.location = t + dist * Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
    cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens, cam.data.clip_end, cam.data.clip_start = lens, 20000, 1
    sc.render.resolution_x, sc.render.resolution_y = res
    # the light rig follows the camera so every shot matches
    for o in [o for o in bpy.data.objects if o.type == "LIGHT"]:
        bpy.data.objects.remove(o)

    def rel(dy, el, d):
        b, f = math.radians(yaw + dy), math.radians(el)
        return t + d * Vector((math.sin(b) * math.cos(f), -math.cos(b) * math.cos(f), math.sin(f)))
    area("key", rel(-62, 48, 330), t, (240, 160), 1.0e6 )
    area("fill", rel(70, 25, 380), t, (160, 260), .35e6 * fill , (.86, .92, 1))
    area("rim", rel(160, 38, 330), t, (300, 70), 1.3e6 , (.9, .95, 1))
    area("top", rel(0, 86, 360), t, (200, 200), (1.1e6 if inside else .35e6))


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    draft = "--draft" in argv
    out = argv[argv.index("--out") + 1] if "--out" in argv else os.path.join(REPO, "docs", "images")
    names = [a for i, a in enumerate(argv) if not a.startswith("--") and (i == 0 or argv[i - 1] != "--out")]
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA", "HIP", "METAL", "ONEAPI"):
        try:
            prefs.compute_device_type = kind
            prefs.get_devices()
            if any(d.type == kind for d in prefs.devices):
                for d in prefs.devices:
                    d.use = d.type == kind
                sc.cycles.device = "GPU"
                break
        except TypeError:
            continue
    sc.cycles.samples = 48 if draft else 512
    sc.cycles.use_denoising = True
    sc.render.resolution_percentage = 50 if draft else 100
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGB"
    M, G = build()
    check_loose(G)
    floor = studio()
    home = {o: o.matrix_world.copy() for o in ALL}
    allk = set(G)
    temp = []

    def stage(show, moves=None, whole=None, floor_z=0.0):
        """Show only these groups; moves = {group: Matrix or offset}; whole = matrix for everything."""
        for o in temp:
            bpy.data.objects.remove(o)
        temp.clear()
        for k, v in G.items():
            mv = (moves or {}).get(k)
            mv = Matrix.Translation(mv) if isinstance(mv, tuple) else mv or Matrix()
            for o in v:
                o.hide_render = k not in show
                o.matrix_world = (whole or Matrix()) @ mv @ home[o]
        floor.location.z = floor_z

    def arr(p0, p1, r=.9):
        arrow(p0, p1, M["orange"], temp, r)
        ALL.pop()

    nrm = Vector((0, -SA, CA))

    def along(n):
        return tuple(nrm * n)

    done = allk
    # lid upside down on the bench: flat outer face on the floor
    flip = Matrix.Rotation(math.pi, 4, "X") @ onlid(0, 40, LID).inverted()

    def hero():
        stage(done)
        aim(-30, 36, 400, (0, 37, 24))

    def front():
        stage(done)
        aim(150, 17, 350, (0, 40, 26), fill=6)

    def rear():
        stage(done)
        aim(-14, 24, 370, (0, 37, 25))

    def social():
        stage(done)
        aim(-30, 32, 540, (-44, 62, 25), res=(1280, 640))

    def exploded():
        spk = Vector((-26.4, 42.5, FLOOR + 10.4))    # turned round so the cone shows
        turn = Matrix.Translation(spk + Vector((-44, -6, 12))) @ Matrix.Rotation(math.radians(200), 4, "Z") @ \
            Matrix.Translation(-spk)
        stage(done, {"ins3": along(13), "ins2": (0, 0, 38), "esp": (0, 0, 62), "scr2": (0, 0, 78),
                     "radar": (0, 34, 78), "amp": (48, 0, 16), "speaker": turn, "lcdscr": along(82), "lcd": along(104),
                     "button": Matrix.Translation(nrm * 92) @ Matrix.Translation((44, -36, 0)), "lid": along(146),
                     "scr3": along(164)})
        aim(-40, 24, 680, (7, 28, 98), res=(1800, 1800), inside=True)

    def step1():
        stage({"box", "ins3", "ins2"}, {"ins3": along(13), "ins2": (0, 0, 40)})
        for x, y in BOSSES:
            p = Vector((x, y, zu(y)))
            arr(p + nrm * 32, p + nrm * 15.5, .7)
        for x, y in E_SCREW:
            arr((x, y, E_Z + 59), (x, y, E_Z + 43), .6)
        aim(-28, 44, 400, (0, 36, 36), res=(1400, 1050), inside=True)

    def step2():
        stage({"box", "ins3", "ins2", "esp", "scr2"}, {"esp": (0, 0, 44), "scr2": (0, 0, 60)})
        arr((21.5, 30, 58), (21.5, 30, 38), 1.1)
        aim(-28, 44, 400, (0, 36, 34), res=(1400, 1050), inside=True)

    def step3():
        stage({"box", "ins3", "ins2", "esp", "scr2", "radar"}, {"radar": (0, 0, 42)})
        arr((14, R_FACE - 1, 82), (14, R_FACE - 1, 60), 1.0)
        aim(-28, 44, 430, (0, 40, 40), res=(1400, 1050), inside=True)

    def step4():
        stage({"box", "ins3", "ins2", "esp", "scr2", "radar", "amp", "speaker"}, {"amp": (0, 0, 40), "speaker": (0, 0, 40)})
        arr((20, 42.5, 40), (20, 42.5, 25), .9)
        arr((-20, 42.5, 40), (-20, 42.5, 25), .9)
        aim(-24, 46, 400, (0, 38, 32), res=(1400, 1050), inside=True)

    def step5():
        stage({"lid", "lcd", "lcdscr"}, {"lcd": (48, 0, 0), "lcdscr": along(-14)}, flip)
        arr((62, -34, 8), (38, -34, 8), 1.1)
        aim(-26, 40, 380, (14, 0, 9), res=(1400, 1050), inside=True)

    def step6():
        stage({"lid", "lcd", "lcdscr", "button"}, {"button": along(-20)}, flip)
        b = flip @ lid_at(*BTN)
        p = b.to_translation()
        arr((p.x, p.y, p.z + 40), (p.x, p.y, p.z + 26), .9)
        aim(-26, 48, 340, (0, 0, 9), res=(1400, 1050), inside=True)

    def step7():
        stage(done, {k: along(26) for k in ("lid", "lcd", "lcdscr", "button")} | {"scr3": along(46)})
        for x, y in BOSSES[:1] + BOSSES[2:3]:
            p = Vector((x, y, zu(y)))
            arr(p + nrm * 72, p + nrm * 55, .7)
        aim(-30, 30, 460, (0, 34, 50), res=(1400, 1050), inside=True)

    shots = {"hero": hero, "front": front, "rear": rear, "social": social, "exploded": exploded, "step-1": step1,
             "step-2": step2, "step-3": step3, "step-4": step4, "step-5": step5, "step-6": step6, "step-7": step7}
    for n in names or shots:
        shots[n]()
        bpy.context.view_layer.update()
        if n == "exploded":                  # where make_images.py should put the numbers
            rx, ry = sc.render.resolution_x, sc.render.resolution_y
            pts = {}
            for o in (o for v in G.values() for o in v if o.type == "MESH"):
                q = [world_to_camera_view(sc, sc.camera, o.matrix_world @ Vector(c)) for c in o.bound_box]
                pts[o.name] = [min(p.x for p in q) * rx, (1 - max(p.y for p in q)) * ry,
                               max(p.x for p in q) * rx, (1 - min(p.y for p in q)) * ry]
            with open(os.path.join(out, "exploded-raw.json"), "w") as f:
                json.dump(pts, f)
        sc.render.filepath = os.path.join(out, (n + "-raw" if n in ("exploded", "social") else n) + ".png")
        bpy.ops.render.render(write_still=True)
        print("wrote", sc.render.filepath)


main()
