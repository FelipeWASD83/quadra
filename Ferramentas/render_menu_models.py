"""White architectural models used by the menus, rendered by Blender (no downloads, everything is built here).

    blender --background --python Ferramentas/render_menu_models.py -- [--only menu,menu-new] [--samples 64] [--scale 50]

Writes Content/Quadra/Arte/. "menu" is the title screen: a whole white model where four blocks are the
options; menu-<option> is the same frame with that block built in colour (shown while it has the focus).
model-<name> are single pieces with a transparent background. menu.json holds where each block lands on
the frame, so the interface puts the label and the click area in the right place.
"""
import json
import math
import random
import sys
from pathlib import Path

import bpy

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Content" / "Quadra" / "Arte"
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def option(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


def linear(hex_color):
    values = [int(hex_color[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in values) + (1.0,)


def material(name, color, roughness=0.75, transmission=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = linear(color)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Transmission Weight"].default_value = transmission
    return mat


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    global MATS
    MATS = {
        "white": material("white", "#F4F5F5"),
        "board": material("board", "#E4E8EA"),
        "street": material("street", "#5B656B", 0.9),
        "line": material("line", "#F4F5F5", 0.9),
        "ink": material("ink", "#2A3238", 0.5),
        "green": material("green", "#5E9C45", 0.12, 0.25),
        "blue": material("blue", "#3F7FC1", 0.12, 0.25),
        "amber": material("amber", "#DE9A1E", 0.12, 0.25),
        "violet": material("violet", "#7F64BC", 0.12, 0.25),
    }


def mesh(name, vertices, faces, mat, bevel=0.012):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vertices, [], faces)
    data.update()
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    data.materials.append(MATS[mat])
    if bevel:
        mod = obj.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 2
        mod.limit_method = "ANGLE"
    return obj


def box(x, y, z, w, d, h, mat="white", bevel=0.012):
    """x, y is the centre of the footprint and z the bottom."""
    a, b = w / 2, d / 2
    v = [(x - a, y - b, z), (x + a, y - b, z), (x + a, y + b, z), (x - a, y + b, z)]
    v += [(px, py, z + h) for px, py, _ in v]
    f = [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    return mesh("box", v, f, mat, bevel)


def house(x, y, z, w, d, h, roof="white", along_x=True):
    box(x, y, z, w, d, h)
    a, b, t = w / 2 + 0.03, d / 2 + 0.03, z + h
    rise = min(w, d) * 0.5
    if along_x:
        v = [(x - a, y - b, t), (x + a, y - b, t), (x + a, y + b, t), (x - a, y + b, t), (x - a, y, t + rise), (x + a, y, t + rise)]
        f = [(3, 2, 1, 0), (0, 1, 5, 4), (2, 3, 4, 5), (1, 2, 5), (3, 0, 4)]
    else:
        v = [(x - a, y - b, t), (x + a, y - b, t), (x + a, y + b, t), (x - a, y + b, t), (x, y - b, t + rise), (x, y + b, t + rise)]
        f = [(3, 2, 1, 0), (0, 1, 4), (2, 3, 5), (1, 2, 5, 4), (3, 0, 4, 5)]
    mesh("roof", v, f, roof, 0.006)


def tower(x, y, z, w, d, h, mat="white", floors=0):
    """Slabs a little wider than the core: reads as floors without a texture."""
    floors = floors or max(2, round(h / 0.16))
    step = h / floors
    box(x, y, z, w * 0.93, d * 0.93, h, mat, 0.004)
    for i in range(floors + 1):
        box(x, y, z + i * step - 0.012, w, d, 0.034, mat, 0.004)
    box(x + w * 0.12, y, z + h, w * 0.34, d * 0.34, 0.09, mat, 0.004)


def tree(x, y, z, size=0.13, mat="white"):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=size, location=(x, y, z + size * 1.7))
    obj = bpy.context.object
    obj.data.materials.append(MATS[mat])
    for poly in obj.data.polygons:
        poly.use_smooth = True
    box(x, y, z, 0.025, 0.025, size * 1.2, "white", 0)


def board(w, d, z=0.0, h=0.14):
    """Foam board: white face, darker core, white back."""
    box(0, 0, z - h, w, d, h * 0.22, "white", 0.004)
    box(0, 0, z - h * 0.78, w * 0.998, d * 0.998, h * 0.56, "board", 0)
    box(0, 0, z - h * 0.22, w, d, h * 0.22, "white", 0.004)


def street_x(y, length, width=0.42, z=0.0):
    box(0, y, z, length, width, 0.012, "street", 0)
    count = int(length / 0.34)
    for i in range(count):
        box(-length / 2 + (i + 0.5) * length / count, y, z + 0.012, 0.15, 0.022, 0.004, "line", 0)


def street_y(x, length, width=0.42, z=0.0):
    box(x, 0, z, width, length, 0.013, "street", 0)
    count = int(length / 0.34)
    for i in range(count):
        box(x, -length / 2 + (i + 0.5) * length / count, z + 0.013, 0.022, 0.15, 0.004, "line", 0)


def block(cx, cy, w, d, rng, tall, accents, z=0.0):
    """One city block: lots along the two long sides and trees in the middle."""
    box(cx, cy, z, w, d, 0.03, "white", 0.006)
    top = z + 0.03
    lots = max(2, round(w / 0.55))
    for side in (-1, 1):
        for i in range(lots):
            x = cx - w / 2 + (i + 0.5) * w / lots
            y = cy + side * (d / 2 - 0.25)
            lw, ld = w / lots * 0.8, 0.38
            mat = accents.pop(0) if accents and rng.random() < 0.3 else "white"
            if rng.random() < tall:
                tower(x, y, top, lw, ld, rng.uniform(0.6, 1.9), mat)
            elif rng.random() < 0.6:
                house(x, y, top, lw * 0.8, ld * 0.85, rng.uniform(0.16, 0.28), mat, rng.random() < 0.5)
            else:
                box(x, y, top, lw, ld, rng.uniform(0.2, 0.5), mat)
    for i in range(lots):
        if rng.random() < 0.7:
            tree(cx - w / 2 + (i + 0.5) * w / lots, cy + rng.uniform(-0.05, 0.05), top, rng.uniform(0.08, 0.12))


def scene_continue():
    rng = random.Random(7)
    board(6.4, 3.6)
    street_x(0.0, 6.4)
    street_y(-1.05, 3.6)
    street_y(1.15, 3.6)
    accents = ["blue", "green", "amber", "violet", "blue", "green"]
    for cx, w, tall in ((-2.2, 1.75, 0.15), (0.05, 1.7, 0.75), (2.3, 1.75, 0.3)):
        block(cx, 0.98, w, 1.4, rng, tall, accents)
        block(cx, -0.98, w, 1.4, rng, tall * 0.55, accents)
    return 7.1


def scene_new():
    board(3.6, 2.7)
    street_x(-0.15, 3.6)
    street_y(-0.35, 2.7)
    for cx, w in ((-1.19, 1.1), (0.83, 1.8)):
        for cy, d in ((0.72, 1.1), (-0.86, 0.85)):
            box(cx, cy, 0, w, d, 0.03, "white", 0.006)
    # The lot being chosen: an acrylic plate with the first house standing on it.
    box(0.62, 0.72, 0.03, 0.86, 0.8, 0.05, "green", 0.01)
    house(0.62, 0.74, 0.08, 0.5, 0.42, 0.26)
    for x, y in ((1.45, 1.0), (1.52, 0.55), (-1.5, 0.9), (-1.0, -0.85), (1.2, -0.9)):
        tree(x, y, 0.03, 0.11)
    return 4.35


def scene_load():
    rng = random.Random(3)
    for i, z in enumerate((0.0, 0.95, 1.9)):
        w, d = 2.5, 1.7
        box(0, 0, z - 0.1, w, d, 0.1, "white", 0.006)
        for x in (-0.8, -0.25, 0.3, 0.85):
            for y in (-0.45, 0.35):
                mat = {(1, 0.3, -0.45): "blue", (0, -0.8, -0.45): "amber", (2, 0.85, -0.45): "green"}.get((i, x, y), "white")
                box(x, y, z, 0.36, 0.42, rng.uniform(0.12, 0.62), mat)
        if i < 2:
            for x in (-w / 2 + 0.08, w / 2 - 0.08):
                for y in (-d / 2 + 0.08, d / 2 - 0.08):
                    box(x, y, z, 0.07, 0.07, 0.86, "ink", 0)
    return 4.4


def scene_settings():
    board(3.0, 2.2)
    for i, (y, x, mat, h) in enumerate(((0.68, 0.5, "white", 0.7), (0.0, -0.55, "blue", 0.95), (-0.68, 0.85, "white", 0.5))):
        box(0, y, 0.0, 2.5, 0.12, 0.02, "street", 0)
        for t in range(6):
            box(-1.2 + t * 0.48, y - 0.17, 0.0, 0.02, 0.1, 0.008, "ink", 0)
        tower(x, y, 0.02, 0.38, 0.38, h, mat)
    return 3.7


SCENES = {"continue": (scene_continue, 1500, 860), "new": (scene_new, 900, 620), "load": (scene_load, 900, 760), "settings": (scene_settings, 900, 620)}


# ---------------------------------------------------------------- title screen

# Footprints (x0, y0, x1, y1) of the option blocks: the 2 x 2 quarter of the game's mark.
OPTIONS = {
    "continue": (-4.3, -3.1, -0.3, -0.3),
    "new": (0.3, -3.1, 3.5, -0.3),
    "load": (0.3, 0.3, 3.5, 2.7),
    "settings": (-2.9, 0.3, -0.3, 2.7),
}
MENU_SIZE = (3440, 1440)
MENU_SPAN, MENU_TARGET, MENU_AZIMUTH, MENU_ELEVATION = 15.2, (-0.95, -0.05, 0.25), -70, 44
CITY_COLORS = ["green", "blue", "amber", "violet"]


def slab(x0, y0, x1, y1, h=0.07):
    box((x0 + x1) / 2, (y0 + y1) / 2, 0, x1 - x0, y1 - y0, h, "white", 0.01)
    return h


def fill_block(rect, rng, tall, colored, high=1.7, back=1.0):
    """Two rows of buildings and trees between them; in colour each building picks a zone colour."""
    x0, y0, x1, y1 = rect
    top = slab(*rect)
    w, d = x1 - x0, y1 - y0
    lots = max(2, round(w / 0.62))
    for row, y in enumerate((y0 + 0.36, y1 - 0.36)):
        for i in range(lots):
            x = x0 + 0.08 + (i + 0.5) * (w - 0.16) / lots
            lw = (w - 0.16) / lots * 0.82
            kind, height, pick = rng.random(), rng.random(), CITY_COLORS[(i * 3 + row) % 4]
            mat = pick if colored else "white"
            if kind < tall:
                tower(x, y, top, lw, 0.46, 0.55 + height * high * (back if row else 0.6), mat)
            elif kind < tall + 0.45:
                house(x, y, top, lw * 0.82, 0.4, 0.18 + height * 0.1, mat, pick in ("green", "amber"))
            else:
                box(x, y, top, lw, 0.46, 0.2 + height * 0.3, mat)
    for i in range(lots * 2):
        if d > 1.6 and rng.random() < 0.8:
            tree(x0 + 0.2 + i * (w - 0.4) / (lots * 2 - 1), (y0 + y1) / 2 + rng.uniform(-0.3, 0.3), top, rng.uniform(0.07, 0.12), "green" if colored else "white")


def option_new(rect, colored):
    x0, y0, x1, y1 = rect
    top = slab(*rect)
    # Empty lots marked on the board, the first house already standing.
    for i in range(3):
        for j in range(2):
            cx, cy = x0 + 0.62 + i * 0.98, y0 + 0.75 + j * 1.3
            first = (i, j) == (1, 0)
            box(cx, cy, top, 0.82, 1.08, 0.03, ("green" if colored else "board") if first or colored and (i + j) % 2 else "board", 0.006)
            if first:
                house(cx, cy + 0.1, top + 0.03, 0.52, 0.5, 0.3, "amber" if colored else "white")
                tree(cx + 0.28, cy - 0.38, top + 0.03, 0.09, "green" if colored else "white")
            else:
                for sx in (-0.36, 0.36):
                    for sy in (-0.48, 0.48):
                        box(cx + sx, cy + sy, top + 0.03, 0.03, 0.03, 0.17, "ink", 0)


def option_load(rect, colored):
    x0, y0, x1, y1 = rect
    top = slab(*rect)
    rng = random.Random(11)
    # Older cities kept on stacked boards.
    for stack, (cx, floors) in enumerate(((x0 + 0.85, 3), (x0 + 2.25, 2))):
        for level in range(floors):
            z = top + 0.02 + level * 0.52
            box(cx, (y0 + y1) / 2, z, 1.2, 1.75, 0.05, "white", 0.005)
            for i in range(3):
                for j in range(4):
                    pick = rng.choice(CITY_COLORS)
                    box(cx - 0.38 + i * 0.38, (y0 + y1) / 2 - 0.62 + j * 0.41, z + 0.05, 0.27, 0.3, rng.uniform(0.07, 0.34),
                        pick if colored and rng.random() < 0.75 else "white", 0.006)
            if level < floors - 1:
                for sx in (-0.55, 0.55):
                    for sy in (-0.82, 0.82):
                        box(cx + sx, (y0 + y1) / 2 + sy, z + 0.05, 0.05, 0.05, 0.47, "ink", 0)


def option_settings(rect, colored):
    x0, y0, x1, y1 = rect
    top = slab(*rect)
    # Buildings that slide on rails with a scale beside them.
    for i, (share, h) in enumerate(((0.75, 0.75), (0.3, 1.05), (0.6, 0.5))):
        y = y0 + 0.45 + i * 0.75
        box((x0 + x1) / 2, y, top, x1 - x0 - 0.4, 0.13, 0.02, "street", 0)
        for t in range(7):
            box(x0 + 0.25 + t * (x1 - x0 - 0.5) / 6, y - 0.19, top, 0.022, 0.1, 0.01, "ink", 0)
        tower(x0 + 0.35 + share * (x1 - x0 - 0.7), y, top + 0.02, 0.36, 0.36, h, ["blue", "violet", "amber"][i] if colored else "white")


def title(text, x, y, size):
    data = bpy.data.curves.new("title", "FONT")
    data.font = bpy.data.fonts.load(str(ROOT / "Content" / "Slate" / "Quadra-Bold.ttf"))
    data.body = text
    data.size = size
    data.extrude = 0.13
    data.bevel_depth = 0.012
    data.align_x = "CENTER"
    obj = bpy.data.objects.new("title", data)
    obj.location = (x, y, 0.21)
    data.materials.append(MATS["ink"])
    bpy.context.scene.collection.objects.link(obj)


def menu_streets():
    box(0, 0, -0.1, 60, 40, 0.1, "board", 0)
    for y in (0.0, -3.4, 3.0, 5.9, -6.1):
        street_x(y, 46, 0.6)
    for x in (0.0, 3.8, 7.4, -4.6 - 3.2, 11.0, -11.4):
        street_y(x, 34, 0.6)


def scene_menu(colored=""):
    menu_streets()
    rng = random.Random(21)
    # The rest of the city stays white and low, so the four options stand out.
    columns = ((4.1, 7.1), (7.7, 10.7), (0.3, 3.5), (-7.5, -0.3), (-11.1, -8.1))
    for x0, x1 in columns:
        for y0, y1 in ((-5.8, -3.7), (3.3, 5.6), (6.2, 8.4)):
            fill_block((x0, y0, x1, y1), rng, 0.12, False, 0.7)
    for x0, x1 in ((4.1, 7.1), (7.7, 10.7), (-11.1, -8.1)):
        fill_block((x0, -3.1, x1, -0.3), rng, 0.12, False, 0.7)
        fill_block((x0, 0.3, x1, 2.7), rng, 0.12, False, 0.7)
    fill_block((-7.5, -3.1, -4.6, -0.3), rng, 0.1, False, 0.6)
    slab(-7.5, 0.3, -3.2, 2.7)
    title("Quadra", -5.2, 1.02, 1.32)
    fill_block(OPTIONS["continue"], random.Random(12), 0.5, colored == "continue", 1.7, 0.3)
    option_new(OPTIONS["new"], colored == "new")
    option_load(OPTIONS["load"], colored == "load")
    option_settings(OPTIONS["settings"], colored == "settings")


def write_menu_rects():
    """Corners of each option block on the frame, from 0 to 1."""
    from bpy_extras.object_utils import world_to_camera_view
    from mathutils import Vector
    scene = bpy.context.scene
    bpy.context.view_layer.update()
    result = {}
    for name, (x0, y0, x1, y1) in OPTIONS.items():
        points = []
        for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
            p = world_to_camera_view(scene, scene.camera, Vector((x, y, 0.07)))
            points.append([round(p.x, 4), round(1 - p.y, 4)])
        result[name] = points
    (OUT / "menu.json").write_text(json.dumps(result, indent="\t") + "\n", encoding="utf-8")


def light_and_camera(span, width, height, azimuth=-62, elevation=38, target=(0.0, 0.0, 0.42)):
    scene = bpy.context.scene
    camera = bpy.data.cameras.new("camera")
    camera.type = "ORTHO"
    camera.ortho_scale = span
    obj = bpy.data.objects.new("camera", camera)
    scene.collection.objects.link(obj)
    azimuth, elevation, distance = math.radians(azimuth), math.radians(elevation), 40.0
    obj.location = (target[0] + distance * math.cos(elevation) * math.cos(azimuth),
                    target[1] + distance * math.cos(elevation) * math.sin(azimuth), target[2] + distance * math.sin(elevation))
    obj.rotation_euler = (math.pi / 2 - elevation, 0, azimuth + math.pi / 2)
    scene.camera = obj
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 2.7
    sun.angle = math.radians(3)
    sun_obj = bpy.data.objects.new("sun", sun)
    sun_obj.rotation_euler = (math.radians(48), 0, math.radians(-118))
    scene.collection.objects.link(sun_obj)
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.75, 0.84, 0.95, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.62
    scene.world = world
    scene.render.engine = "CYCLES"
    scene.cycles.samples = int(option("--samples", "96"))
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = width, height
    scene.render.resolution_percentage = int(option("--scale", "100"))
    use_gpu(scene)
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"


def use_gpu(scene):
    preferences = bpy.context.preferences.addons["cycles"].preferences
    preferences.compute_device_type = "OPTIX"
    preferences.get_devices()
    for device in preferences.devices:
        device.use = device.type == "OPTIX"
    if any(device.use for device in preferences.devices):
        scene.cycles.device = "GPU"


def main():
    # The blocks alone (continue, new, load, settings) are only for tuning a model.
    only = option("--only", "menu,menu-continue,menu-new,menu-load,menu-settings")
    OUT.mkdir(parents=True, exist_ok=True)
    for name, (build, width, height) in SCENES.items():
        if name not in only.split(","):
            continue
        reset()
        span = build()
        light_and_camera(span, width, height)
        bpy.context.scene.render.filepath = str(OUT / f"model-{name}.png")
        bpy.ops.render.render(write_still=True)
        print(f"QUADRA model-{name}.png")
    for name in ("menu", "menu-continue", "menu-new", "menu-load", "menu-settings"):
        if name not in only.split(","):
            continue
        reset()
        scene_menu(name.partition("-")[2])
        light_and_camera(MENU_SPAN, *MENU_SIZE, MENU_AZIMUTH, MENU_ELEVATION, MENU_TARGET)
        if name == "menu":
            write_menu_rects()
        bpy.context.scene.render.film_transparent = False
        bpy.context.scene.render.image_settings.color_mode = "RGB"
        bpy.context.scene.render.filepath = str(OUT / f"{name}.png")
        bpy.ops.render.render(write_still=True)
        print(f"QUADRA {name}.png")


main()
