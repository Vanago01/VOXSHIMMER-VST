"""VOXSHIMMER - interface art, built and rendered in Blender.

    blender --background --factory-startup --python build_assets.py -- [options]

    --out DIR        where the images go (default: ../UI next to this file)
    --draft          half size and few samples, for looking at changes quickly
    --only a,b,c     render only these: faceplate, knobs, freeze, puck, glass, nebula
    --save FILE      also save the scene as a .blend file

The scene is a white instrument seen from straight above: lacquered cards on a satin body,
a window of dark glass in an iridescent rim, dials with anodised skirts. Sizes and positions
come from layout.py, the same numbers the plug-in uses to place its controls.
"""

import bpy
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import layout as L  # noqa: E402

S = 0.01            # Blender units per logical pixel


# ------------------------------------------------------------------------------ options
def options():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    opt = {"out": os.path.normpath(os.path.join(HERE, "..", "UI")), "draft": False, "only": None, "save": None, "zoom": 1.0}
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--draft":
            opt["draft"] = True
        elif a == "--out" and i + 1 < len(argv):
            i += 1
            opt["out"] = argv[i]
        elif a == "--only" and i + 1 < len(argv):
            i += 1
            opt["only"] = set(argv[i].split(","))
        elif a == "--zoom" and i + 1 < len(argv):
            i += 1
            opt["zoom"] = float(argv[i])
        elif a == "--save" and i + 1 < len(argv):
            i += 1
            opt["save"] = argv[i]
        i += 1
    return opt


OPT = options()


def wanted(name):
    return OPT["only"] is None or name in OPT["only"]


# ------------------------------------------------------------------------------ helpers
def bu(x, y):
    """Logical pixels (origin top left, y down) to Blender units (origin centre, y up)."""
    return ((x - L.W / 2.0) * S, (L.H / 2.0 - y) * S)


def link(obj, collection=None):
    (collection or bpy.context.scene.collection).objects.link(obj)
    return obj


def make_mesh(name, verts, faces, material, smooth=True, collection=None):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    for p in mesh.polygons:
        p.use_smooth = smooth
    try:
        mesh.set_sharp_from_angle(angle=math.radians(40.0))
    except Exception:
        pass
    obj = bpy.data.objects.new(name, mesh)
    if material is not None:
        mesh.materials.append(material)
    return link(obj, collection)


def rounded_outline(hw, hh, r, seg=10):
    """A rounded rectangle around the origin, counter-clockwise."""
    r = max(1.0e-4, min(r, hw - 1.0e-4, hh - 1.0e-4))
    pts = []
    corners = [(hw - r, hh - r, 0.0), (-(hw - r), hh - r, 90.0), (-(hw - r), -(hh - r), 180.0), (hw - r, -(hh - r), 270.0)]
    for cx, cy, start in corners:
        for i in range(seg + 1):
            a = math.radians(start + 90.0 * i / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def bevel_up(inset, z_top, b, n=5):
    """Profile points of a rounded edge that goes from a wall up onto a top."""
    return [(inset + b * (1.0 - math.cos(math.radians(90.0 * i / n))), z_top - b + b * math.sin(math.radians(90.0 * i / n)))
            for i in range(n + 1)]


def bevel_down(inset, z_top, b, n=5):
    """Profile points of a rounded edge that goes from a top down into a wall at 'inset'."""
    return [(inset - b + b * math.sin(math.radians(90.0 * i / n)), z_top - b + b * math.cos(math.radians(90.0 * i / n)))
            for i in range(n + 1)]


def sweep_rect(name, rect, radius, profile, material, cap=True, seg=10, collection=None):
    """Sweeps a profile of (inset, z) points around a rounded rectangle given in pixels."""
    x, y, w, h = rect
    cx, cy = bu(x + w / 2.0, y + h / 2.0)
    hw, hh, r = w * S / 2.0, h * S / 2.0, radius * S
    verts, faces = [], []
    ring = 4 * (seg + 1)
    for inset, z in profile:
        for px, py in rounded_outline(hw - inset, hh - inset, r - inset, seg):
            verts.append((cx + px, cy + py, z))
    for k in range(len(profile) - 1):
        a, b = k * ring, (k + 1) * ring
        for i in range(ring):
            j = (i + 1) % ring
            faces.append((a + i, a + j, b + j, b + i))
    if cap:
        last = (len(profile) - 1) * ring
        faces.append(tuple(last + i for i in range(ring)))
    return make_mesh(name, verts, faces, material, collection=collection)


def lathe(name, centre, profile, material, cap=True, seg=96, collection=None, origin=None):
    """Turns a profile of (radius, z) points around a vertical axis. centre in pixels."""
    cx, cy = origin if origin is not None else bu(*centre)
    verts, faces = [], []
    for r, z in profile:
        for i in range(seg):
            a = 2.0 * math.pi * i / seg
            verts.append((cx + r * math.cos(a), cy + r * math.sin(a), z))
    for k in range(len(profile) - 1):
        a, b = k * seg, (k + 1) * seg
        for i in range(seg):
            j = (i + 1) % seg
            faces.append((a + i, a + j, b + j, b + i))
    if cap:
        last = (len(profile) - 1) * seg
        faces.append(tuple(last + i for i in range(seg)))
    return make_mesh(name, verts, faces, material, collection=collection)


def flat_rect(name, rect, radius, z, material, seg=10, collection=None):
    x, y, w, h = rect
    cx, cy = bu(x + w / 2.0, y + h / 2.0)
    pts = rounded_outline(w * S / 2.0, h * S / 2.0, radius * S, seg)
    verts = [(cx + px, cy + py, z) for px, py in pts]
    return make_mesh(name, verts, [tuple(range(len(verts)))], material, smooth=False, collection=collection)


# ------------------------------------------------------------------------------ materials
def principled(name, **values):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.bl_idname == "ShaderNodeBsdfPrincipled")
    for key, value in values.items():
        label = key.replace("_", " ")
        socket = next((i for i in bsdf.inputs if i.name.lower() == label.lower()), None)
        if socket is not None:
            socket.default_value = value
    return mat, bsdf


def add_grain(mat, bsdf, scale=1400.0, strength=0.04):
    """A fine satin grain, so large surfaces are not perfectly flat."""
    nt = mat.node_tree
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 2.0
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.002
    nt.links.new(noise.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs[0], bsdf.inputs["Normal"])


def add_film(mat, bsdf, low=330.0, high=620.0, scale=0.35, angle=35.0):
    """Anodised colour: the thickness of the oxide film runs across the part, and with it
    the colour - pink, violet, blue, a breath of teal."""
    nt = mat.node_tree
    coords = nt.nodes.new("ShaderNodeTexCoord")
    mapping = nt.nodes.new("ShaderNodeMapping")
    mapping.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(angle))
    mapping.inputs["Scale"].default_value = (scale, scale, scale)
    wave = nt.nodes.new("ShaderNodeTexWave")
    wave.inputs["Scale"].default_value = 1.0
    wave.inputs["Distortion"].default_value = 1.2
    wave.inputs["Detail"].default_value = 1.0
    ramp = nt.nodes.new("ShaderNodeMapRange")
    ramp.inputs["To Min"].default_value = low
    ramp.inputs["To Max"].default_value = high
    nt.links.new(coords.outputs["Object"], mapping.inputs["Vector"])
    nt.links.new(mapping.outputs[0], wave.inputs["Vector"])
    nt.links.new(wave.outputs[0], ramp.inputs["Value"])
    nt.links.new(ramp.outputs[0], bsdf.inputs["Thin Film Thickness"])


def add_spectrum(mat, bsdf):
    """The accent of the instrument as the colour of its metal parts: it runs from pink on
    the left through magenta and purple to ice blue on the right."""
    nt = mat.node_tree
    coords = nt.nodes.new("ShaderNodeTexCoord")
    split = nt.nodes.new("ShaderNodeSeparateXYZ")
    span = nt.nodes.new("ShaderNodeMapRange")
    span.inputs["From Min"].default_value = -L.W * S / 2.0
    span.inputs["From Max"].default_value = L.W * S / 2.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    stops = [(0.0, (1.0, 0.42, 0.66, 1.0)), (0.34, (0.90, 0.42, 0.86, 1.0)), (0.66, (0.62, 0.42, 0.98, 1.0)), (1.0, (0.42, 0.72, 1.0, 1.0))]
    elements = ramp.color_ramp.elements
    while len(elements) < len(stops):
        elements.new(0.5)
    for e, (pos, colour) in zip(elements, stops):
        e.position = pos
        e.color = colour
    nt.links.new(coords.outputs["Object"], split.inputs[0])
    nt.links.new(split.outputs["X"], span.inputs["Value"])
    nt.links.new(span.outputs[0], ramp.inputs[0])
    nt.links.new(ramp.outputs[0], bsdf.inputs["Base Color"])


def add_dome(mat, bsdf, rect, amount=0.35):
    """Lets a flat pane of glass reflect like a gently curved one: seen from straight above,
    a flat mirror would show the same patch of sky everywhere."""
    x, y, w, h = rect
    cx, cy = bu(x + w / 2.0, y + h / 2.0)
    nt = mat.node_tree
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    sub = nt.nodes.new("ShaderNodeVectorMath")
    sub.operation = "SUBTRACT"
    sub.inputs[1].default_value = (cx, cy, 0.0)
    mul = nt.nodes.new("ShaderNodeVectorMath")
    mul.operation = "MULTIPLY"
    mul.inputs[1].default_value = (amount / (w * S / 2.0), amount / (w * S / 2.0), 0.0)
    add = nt.nodes.new("ShaderNodeVectorMath")
    add.operation = "ADD"
    add.inputs[1].default_value = (0.0, 0.0, 1.0)
    norm = nt.nodes.new("ShaderNodeVectorMath")
    norm.operation = "NORMALIZE"
    nt.links.new(geo.outputs["Position"], sub.inputs[0])
    nt.links.new(sub.outputs[0], mul.inputs[0])
    nt.links.new(mul.outputs[0], add.inputs[0])
    nt.links.new(add.outputs[0], norm.inputs[0])
    nt.links.new(norm.outputs[0], bsdf.inputs["Normal"])


class Materials:
    def __init__(self):
        self.body, b = principled("body", base_color=(0.80, 0.80, 0.86, 1.0), roughness=0.62)
        add_grain(self.body, b, 1600.0, 0.05)

        self.card, b = principled("card", base_color=(0.93, 0.93, 0.95, 1.0), roughness=0.34,
                                  coat_weight=0.35, coat_roughness=0.12)
        add_grain(self.card, b, 2200.0, 0.02)

        self.bezel, _ = principled("bezel", base_color=(0.90, 0.90, 0.93, 1.0), roughness=0.30,
                                   coat_weight=0.5, coat_roughness=0.08)

        self.lip, b = principled("lip", base_color=(0.86, 0.86, 0.92, 1.0), metallic=1.0, roughness=0.22)
        add_spectrum(self.lip, b)

        self.glass, _ = principled("glass", base_color=(0.004, 0.003, 0.010, 1.0), roughness=0.05,
                                   coat_weight=1.0, coat_roughness=0.03)

        self.smoked, _ = principled("smoked", base_color=(0.012, 0.010, 0.020, 1.0), roughness=0.16,
                                    coat_weight=1.0, coat_roughness=0.05)

        self.knob, _ = principled("knob", base_color=(0.94, 0.94, 0.96, 1.0), roughness=0.26,
                                  coat_weight=0.7, coat_roughness=0.06)

        self.skirt, b = principled("skirt", base_color=(0.88, 0.88, 0.94, 1.0), metallic=1.0, roughness=0.26)
        add_spectrum(self.skirt, b)

        self.metal, _ = principled("metal", base_color=(0.78, 0.78, 0.82, 1.0), metallic=1.0, roughness=0.28)

        self.ice_off, _ = principled("ice_off", base_color=(0.80, 0.89, 0.97, 1.0), roughness=0.16,
                                     transmission_weight=0.45, ior=1.31, coat_weight=0.9, coat_roughness=0.05)
        self.ice_on, _ = principled("ice_on", base_color=(0.55, 0.84, 1.0, 1.0), roughness=0.16,
                                    transmission_weight=0.25, ior=1.31, coat_weight=0.9, coat_roughness=0.05,
                                    emission_color=(0.30, 0.72, 1.0, 1.0), emission_strength=1.15)

        self.puck, _ = principled("puck", base_color=(0.96, 0.92, 1.0, 1.0), roughness=0.08,
                                  transmission_weight=0.8, ior=1.5, coat_weight=1.0,
                                  emission_color=(0.85, 0.45, 0.95, 1.0), emission_strength=0.6)

        self.gem, b = principled("gem", base_color=(0.97, 0.94, 1.0, 1.0), roughness=0.02,
                                 transmission_weight=1.0, ior=1.9, coat_weight=0.5)
        b.inputs["Thin Film Thickness"].default_value = 480.0

        # what the overlays are measured with
        self.mirror, _ = principled("mirror", base_color=(0.0, 0.0, 0.0, 1.0), roughness=0.07,
                                    coat_weight=1.0, coat_roughness=0.04)
        self.chalk, _ = principled("chalk", base_color=(0.8, 0.8, 0.8, 1.0), roughness=1.0, specular_ior_level=0.0)


# ------------------------------------------------------------------------------ scene
def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"

    # the graphics card if there is one, the processor otherwise
    scene.cycles.device = "CPU"
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for kind in ("OPTIX", "CUDA"):
            try:
                prefs.compute_device_type = kind
                prefs.get_devices()
                found = [d for d in prefs.devices if d.type == kind]
                if found:
                    for d in prefs.devices:
                        d.use = d.type == kind
                    scene.cycles.device = "GPU"
                    print("rendering on", kind, found[0].name)
                    break
            except Exception:
                continue
    except Exception as e:
        print("no GPU for Cycles:", e)

    scene.cycles.use_denoising = True
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.01
    scene.cycles.max_bounces = 8
    scene.cycles.transparent_max_bounces = 8

    try:
        scene.view_settings.view_transform = "Standard"
        scene.view_settings.look = "None"
    except Exception as e:
        print("colour management:", e)
    scene.view_settings.exposure = 0.0
    scene.view_settings.gamma = 1.0

    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    scene.world = world
    background = next(n for n in world.node_tree.nodes if n.bl_idname == "ShaderNodeBackground")
    background.inputs["Color"].default_value = (0.96, 0.96, 1.0, 1.0)
    background.inputs["Strength"].default_value = 0.56
    return scene


def add_lights(scene):
    """Light from the upper left, as on every interface; soft, with long quiet shadows."""
    sun_data = bpy.data.lights.new("key", "SUN")
    sun_data.energy = 1.5
    sun_data.angle = math.radians(30.0)
    sun = link(bpy.data.objects.new("key", sun_data))
    sun.rotation_euler = (math.radians(-30.0), math.radians(-19.0), 0.0)        # shines down and to the lower right

    # a long soft window overhead: what the glass and the lacquer reflect
    box_data = bpy.data.lights.new("window", "AREA")
    box_data.shape = "RECTANGLE"
    box_data.size = 26.0
    box_data.size_y = 9.0
    box_data.energy = 650.0
    box = link(bpy.data.objects.new("window", box_data))
    box.location = (-9.0, 13.0, 22.0)
    look_at(box, (0.0, 0.0, 0.0))

    # a breath of the nebula in two corners
    for name, colour, location, energy in (("pink", (1.0, 0.33, 0.62), (-7.6, 5.2, 2.2), 30.0),
                                           ("violet", (0.62, 0.36, 1.0), (7.8, -5.3, 2.2), 36.0)):
        data = bpy.data.lights.new(name, "AREA")
        data.shape = "DISK"
        data.size = 5.0
        data.energy = energy
        data.color = colour
        obj = link(bpy.data.objects.new(name, data))
        obj.location = location
    return sun


def look_at(obj, target):
    from mathutils import Vector
    direction = Vector(target) - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def add_camera(scene):
    data = bpy.data.cameras.new("camera")
    data.type = "ORTHO"
    data.clip_start = 0.1
    data.clip_end = 200.0
    cam = link(bpy.data.objects.new("camera", data))
    cam.location = (0.0, 0.0, 50.0)
    scene.camera = cam
    return cam


def aim(scene, cam, rect, pixels_per_unit, offset=(0.0, 0.0)):
    """Points the camera at a rectangle given in logical pixels."""
    x, y, w, h = rect
    cx, cy = bu(x + w / 2.0, y + h / 2.0)
    cam.location = (cx + offset[0], cy + offset[1], 50.0)
    cam.data.ortho_scale = max(w, h) * S
    scale = pixels_per_unit * (0.5 if OPT["draft"] else 1.0)
    scene.render.resolution_x = max(4, int(round(w * scale)))
    scene.render.resolution_y = max(4, int(round(h * scale)))
    scene.render.resolution_percentage = 100


def render(scene, path, samples, transparent=False, jpeg=False):
    scene.cycles.samples = max(8, samples // (4 if OPT["draft"] else 1))
    scene.render.film_transparent = transparent
    settings = scene.render.image_settings
    try:
        settings.media_type = "IMAGE"
    except Exception:
        pass
    if jpeg:
        settings.file_format = "JPEG"
        settings.color_mode = "RGB"
        settings.quality = 94
    else:
        settings.file_format = "PNG"
        settings.color_mode = "RGBA" if transparent else "RGB"
        settings.color_depth = "8"
        settings.compression = 60
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    print("wrote", path)


# ------------------------------------------------------------------------------ parts
CARD_H = 0.085          # how far the cards stand off the body
KNOB_SEG = 128


def knob_profile(r, base_z):
    """A dial: an anodised skirt and a lacquered cap with a shallow dish on top."""
    skirt_h = 0.22 * r
    cap_r = 0.86 * r
    cap_h = 0.78 * r
    b = 0.10 * r
    skirt = [(r, base_z)] + [(r - s, z) for s, z in bevel_up(0.0, base_z + skirt_h, 0.035 * r, 4)] + [(cap_r + 0.02 * r, base_z + skirt_h)]
    top = base_z + skirt_h + cap_h
    cap = [(cap_r, base_z + skirt_h)] + [(cap_r - s, z) for s, z in bevel_up(0.0, top, b, 8)]
    dish = [(cap_r - b - 0.04 * r, top), (0.62 * r, top - 0.020 * r), (0.40 * r, top - 0.046 * r), (0.16 * r, top - 0.062 * r), (0.0001, top - 0.066 * r)]
    return skirt, cap + dish


def add_knob(name, centre, radius_px, base_z, mats, collection=None, origin=None):
    skirt, cap = knob_profile(radius_px * S, base_z)
    a = lathe(name + "_skirt", centre, skirt, mats.skirt, cap=False, seg=KNOB_SEG, collection=collection, origin=origin)
    b = lathe(name + "_cap", centre, cap, mats.knob, cap=True, seg=KNOB_SEG, collection=collection, origin=origin)
    return [a, b]


def add_ring(name, centre, r_out, r_in, base_z, height, material, collection=None, origin=None):
    b = min(0.25 * (r_out - r_in), 0.4 * height) * S if height * S > 0 else 0.004
    ro, ri, top = r_out * S, r_in * S, base_z + height * S
    profile = [(ro, base_z)] + [(ro - s, z) for s, z in bevel_up(0.0, top, b, 4)]
    profile += [(ri + b - s + 0.0, z) for s, z in [(b * math.sin(math.radians(90.0 * i / 4)), top - b + b * math.cos(math.radians(90.0 * i / 4))) for i in range(5)]]
    profile += [(ri, base_z)]
    return lathe(name, centre, profile, material, cap=False, seg=KNOB_SEG, collection=collection, origin=origin)


def add_window(name, rect, rim, radius, base_z, height, mats, glass, collection=None, lip=True):
    """A pane of glass in a raised rim: returns the glass object."""
    t = rim * S
    top = base_z + height
    floor = base_z + 0.012
    b = min(0.3 * t, 0.4 * height)
    profile = [(0.0, base_z)] + bevel_up(0.0, top, b, 5) + bevel_down(t, top, b, 5) + [(t, floor)]
    sweep_rect(name + "_rim", rect, radius, profile, mats.bezel, cap=False, collection=collection)
    if lip:
        w = min(0.022, 0.4 * t)
        sweep_rect(name + "_lip", rect, radius, [(t, floor + 0.006), (t + w, floor + 0.006), (t + w, floor)], mats.lip, cap=False, collection=collection)
    x, y, w_, h_ = rect
    inner = (x + rim, y + rim, w_ - 2 * rim, h_ - 2 * rim)
    return flat_rect(name + "_glass", inner, max(2.0, radius - rim), floor, glass, collection=collection)


def build_faceplate(mats):
    objects = {}

    # the body: larger than the picture, so no edge shows
    size = 30.0
    make_mesh("body", [(-size, -size, 0.0), (size, -size, 0.0), (size, size, 0.0), (-size, size, 0.0)], [(0, 1, 2, 3)], mats.body, smooth=False)

    card_profile = [(0.0, 0.0)] + bevel_up(0.0, CARD_H, 0.022, 6)
    for name, rect in (("left", L.LEFT_CARD), ("right", L.RIGHT_CARD), ("main", L.MAIN_CARD), ("detail", L.DETAIL_CARD)):
        sweep_rect("card_" + name, rect, L.CARD_RADIUS, card_profile, mats.card)

    # the display, the preset window and the MORPH pad
    glass_main, b = principled("glass_main", base_color=(0.004, 0.003, 0.010, 1.0), roughness=0.22, coat_weight=1.0, coat_roughness=0.16)
    add_dome(glass_main, b, L.glass_rect(L.SCREEN, L.SCREEN_RIM), 0.42)
    objects["glass_main"] = add_window("screen", L.SCREEN, L.SCREEN_RIM, 20, 0.0, 0.11, mats, glass_main)

    glass_preset, b = principled("glass_preset", base_color=(0.004, 0.003, 0.010, 1.0), roughness=0.22, coat_weight=1.0, coat_roughness=0.16)
    add_dome(glass_preset, b, L.glass_rect(L.PRESET, L.PRESET_RIM), 0.42)
    objects["glass_preset"] = add_window("preset", L.PRESET, L.PRESET_RIM, 20, 0.0, 0.07, mats, glass_preset)

    glass_morph, b = principled("glass_morph", base_color=(0.004, 0.003, 0.010, 1.0), roughness=0.22, coat_weight=1.0, coat_roughness=0.16)
    add_dome(glass_morph, b, L.glass_rect(L.MORPH, L.MORPH_RIM), 0.42)
    objects["glass_morph"] = add_window("morph", L.MORPH, L.MORPH_RIM, 12, CARD_H, 0.05, mats, glass_morph)

    # the main controls: a ring of smoked glass for the light, and the dial inside it
    for i, x in enumerate(L.MAIN_X):
        centre = (x, L.MAIN_Y)
        if i == L.FREEZE_INDEX:
            add_ring("freeze_base", centre, L.MAIN_RING_OUT - 6, L.FREEZE_R + 1, CARD_H, 4.0, mats.skirt)
            continue
        add_ring("ring_%d" % i, centre, L.MAIN_RING_OUT, L.MAIN_RING_IN, CARD_H, 2.6, mats.smoked)
        add_knob("main_%d" % i, centre, L.MAIN_KNOB_R, CARD_H, mats)

    for i, (x, y, r) in enumerate(L.LEFT_KNOBS):
        add_knob("left_%d" % i, (x, y), r, CARD_H, mats)

    for i, (x, y, r) in enumerate(L.RIGHT_KNOBS):
        add_knob("right_%d" % i, (x, y), r, CARD_H, mats)

    return objects


# ------------------------------------------------------------------------------ renders
def render_faceplate(scene, cam, out):
    aim(scene, cam, (0, 0, L.W, L.H), 2.0)
    render(scene, os.path.join(out, "faceplate.jpg"), 160, jpeg=True)


def make_overlay(scene, cam, out, name, glass_obj, rect, mats):
    """What the glass adds on top of whatever the plug-in draws behind it: the reflection of
    the window overhead (white, more or less transparent) and the shade of the rim (black)."""
    import numpy as np

    original = glass_obj.data.materials[0]
    tmp = os.path.join(out, "_tmp_" + name)
    passes = {}

    for key, material in (("shine", None), ("shade", mats.chalk)):
        if material is not None:
            glass_obj.data.materials[0] = material
        aim(scene, cam, rect, 2.0)
        render(scene, tmp + "_" + key + ".png", 200)
        image = bpy.data.images.load(tmp + "_" + key + ".png")
        w, h = image.size
        passes[key] = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)
        bpy.data.images.remove(image)
        os.remove(tmp + "_" + key + ".png")

    glass_obj.data.materials[0] = original

    shine = passes["shine"][:, :, :3].max(axis=2)
    shine = np.clip((shine - np.percentile(shine, 5)) * 1.25, 0.0, 0.5)

    shade = passes["shade"][:, :, :3].mean(axis=2)
    open_level = np.percentile(shade, 80)
    shade = np.clip(1.0 - shade / max(open_level, 1.0e-4), 0.0, 1.0) * 0.75

    h, w = shine.shape
    rgba = np.zeros((h, w, 4), dtype=np.float32)
    bright = shine >= shade
    rgba[:, :, 0:3] = np.where(bright[:, :, None], 1.0, 0.0)
    rgba[:, :, 3] = np.where(bright, shine, shade)

    result = bpy.data.images.new(name, w, h, alpha=True)
    result.pixels = rgba.reshape(-1).tolist()
    result.filepath_raw = os.path.join(out, name + ".png")
    result.file_format = "PNG"
    result.save()
    bpy.data.images.remove(result)
    print("wrote", os.path.join(out, name + ".png"))


def sprite_stage(mats, origin):
    """A small patch of card far from the faceplate, lit the same way, for the sprites."""
    ox, oy = origin
    catcher = make_mesh("catcher", [(ox - 3, oy - 3, CARD_H), (ox + 3, oy - 3, CARD_H), (ox + 3, oy + 3, CARD_H), (ox - 3, oy + 3, CARD_H)],
                        [(0, 1, 2, 3)], mats.card, smooth=False)
    catcher.is_shadow_catcher = True
    return catcher


def render_sprite(scene, cam, out, name, origin, canvas_px, samples=220):
    cam.location = (origin[0], origin[1], 50.0)
    cam.data.ortho_scale = canvas_px * S
    scale = 2.0 * (0.5 if OPT["draft"] else 1.0) * OPT["zoom"]
    scene.render.resolution_x = scene.render.resolution_y = int(round(canvas_px * scale))
    render(scene, os.path.join(out, name + ".png"), samples, transparent=True)


def build_nebula(scene, cam, out):
    """The sky behind the glass: no lights, only a plane that glows."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    try:
        scene.view_settings.view_transform = "Standard"
    except Exception:
        pass
    world = bpy.data.worlds.new("world")
    world.use_nodes = True
    scene.world = world
    next(n for n in world.node_tree.nodes if n.bl_idname == "ShaderNodeBackground").inputs["Strength"].default_value = 0.0

    mat = bpy.data.materials.new("nebula")
    mat.use_nodes = True
    nt = mat.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)

    output = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(emit.outputs[0], output.inputs["Surface"])
    coords = nt.nodes.new("ShaderNodeTexCoord")

    def noise(scale, detail, rough, distortion, offset):
        mapping = nt.nodes.new("ShaderNodeMapping")
        mapping.inputs["Location"].default_value = offset
        node = nt.nodes.new("ShaderNodeTexNoise")
        node.inputs["Scale"].default_value = scale
        node.inputs["Detail"].default_value = detail
        node.inputs["Roughness"].default_value = rough
        node.inputs["Distortion"].default_value = distortion
        nt.links.new(coords.outputs["Object"], mapping.inputs["Vector"])
        nt.links.new(mapping.outputs[0], node.inputs["Vector"])
        return node

    def ramp(source, stops):
        node = nt.nodes.new("ShaderNodeValToRGB")
        elements = node.color_ramp.elements
        while len(elements) < len(stops):
            elements.new(0.5)
        for e, (pos, colour) in zip(elements, stops):
            e.position = pos
            e.color = colour
        nt.links.new(source.outputs[0], node.inputs[0])
        return node

    def mix(kind, a, b, factor=1.0):
        node = nt.nodes.new("ShaderNodeMixRGB")
        node.blend_type = kind
        node.inputs[0].default_value = factor
        nt.links.new(a.outputs[0], node.inputs[1])
        nt.links.new(b.outputs[0], node.inputs[2])
        return node

    black = (0.0, 0.0, 0.0, 1.0)
    # magenta cloud from the upper left, violet from the lower right, a thin blue veil, dust lanes
    def region(centre, radius):
        """White around a point, black beyond the radius: where a cloud is allowed to be."""
        mapping = nt.nodes.new("ShaderNodeMapping")
        mapping.inputs["Location"].default_value = (-centre[0] / radius, -centre[1] / radius, 0.0)
        mapping.inputs["Scale"].default_value = (1.0 / radius, 1.0 / radius, 1.0)
        gradient = nt.nodes.new("ShaderNodeTexGradient")
        gradient.gradient_type = "SPHERICAL"
        nt.links.new(coords.outputs["Object"], mapping.inputs["Vector"])
        nt.links.new(mapping.outputs[0], gradient.inputs["Vector"])
        return gradient

    magenta = ramp(noise(0.34, 9.0, 0.62, 0.9, (3.1, 1.7, 0.0)),
                   [(0.46, black), (0.60, (0.050, 0.006, 0.028, 1.0)), (0.74, (0.30, 0.036, 0.16, 1.0)), (0.92, (1.0, 0.30, 0.60, 1.0))])
    violet = ramp(noise(0.27, 9.0, 0.60, 1.0, (-6.4, 8.2, 2.0)),
                  [(0.46, black), (0.60, (0.018, 0.008, 0.062, 1.0)), (0.74, (0.14, 0.060, 0.40, 1.0)), (0.92, (0.60, 0.36, 1.0, 1.0))])
    veil = ramp(noise(0.55, 6.0, 0.55, 3.2, (11.0, -4.0, 5.0)),
                [(0.58, black), (0.78, (0.006, 0.022, 0.050, 1.0)), (0.95, (0.10, 0.28, 0.46, 1.0))])
    dust = ramp(noise(0.9, 10.0, 0.7, 0.8, (1.0, 21.0, 9.0)),
                [(0.34, (0.12, 0.12, 0.12, 1.0)), (0.66, (1.0, 1.0, 1.0, 1.0))])

    magenta = mix("MULTIPLY", magenta, region((-2.3, 1.5), 5.2))
    violet = mix("MULTIPLY", violet, region((3.4, -1.7), 5.0))
    veil = mix("MULTIPLY", veil, region((0.6, 0.4), 6.5))

    clouds = mix("ADD", mix("ADD", magenta, violet), veil)
    clouds = mix("MULTIPLY", clouds, dust)

    # stars: three layers of points, the far ones small and many
    def stars(scale, threshold, brightness, offset):
        mapping = nt.nodes.new("ShaderNodeMapping")
        mapping.inputs["Location"].default_value = offset
        voronoi = nt.nodes.new("ShaderNodeTexVoronoi")
        voronoi.inputs["Scale"].default_value = scale
        nt.links.new(coords.outputs["Object"], mapping.inputs["Vector"])
        nt.links.new(mapping.outputs[0], voronoi.inputs["Vector"])
        dots = nt.nodes.new("ShaderNodeValToRGB")
        dots.color_ramp.elements[0].position = 0.0
        dots.color_ramp.elements[0].color = (brightness, brightness, brightness, 1.0)
        dots.color_ramp.elements[1].position = threshold
        dots.color_ramp.elements[1].color = black
        nt.links.new(voronoi.outputs["Distance"], dots.inputs[0])
        # not every cell has a star
        gate = nt.nodes.new("ShaderNodeValToRGB")
        gate.color_ramp.elements[0].position = 0.62
        gate.color_ramp.elements[0].color = black
        gate.color_ramp.elements[1].position = 0.95
        gate.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(voronoi.outputs["Color"], gate.inputs[0])
        return mix("MULTIPLY", dots, gate)

    sky = mix("ADD", clouds, stars(46.0, 0.13, 0.55, (0.0, 0.0, 0.0)))
    sky = mix("ADD", sky, stars(19.0, 0.085, 1.4, (4.0, 9.0, 3.0)))
    sky = mix("ADD", sky, stars(8.0, 0.065, 4.0, (-7.0, 2.0, 6.0)))

    base = nt.nodes.new("ShaderNodeRGB")
    base.outputs[0].default_value = (0.0022, 0.0016, 0.0050, 1.0)
    sky = mix("ADD", sky, base)
    nt.links.new(sky.outputs[0], emit.inputs["Color"])
    emit.inputs["Strength"].default_value = 1.0

    w, h = 10.24, 3.84
    make_mesh("sky", [(-w / 2, -h / 2, 0.0), (w / 2, -h / 2, 0.0), (w / 2, h / 2, 0.0), (-w / 2, h / 2, 0.0)], [(0, 1, 2, 3)], mat, smooth=False)

    cam = add_camera(scene)
    cam.data.ortho_scale = w
    scale = 0.5 if OPT["draft"] else 1.0
    scene.render.resolution_x = int(2048 * scale)
    scene.render.resolution_y = int(768 * scale)
    render(scene, os.path.join(out, "nebula.jpg"), 16, jpeg=True)


def forget_local_paths(scene):
    """A .blend remembers where it last rendered to and where its file browsers stood. Those are
    folders on the machine of whoever made it, and none of that belongs in a published file."""
    # These fields have a fixed size, and a shorter text leaves the end of the old one behind
    # in the file: fill the whole field first, then write what should be there.
    filler = "." * 1200
    scene.render.filepath = filler
    scene.render.filepath = "//../UI/"
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and getattr(space, "params", None) is not None:
                    try:
                        space.params.directory = filler.encode()
                        space.params.directory = b"//"
                    except Exception:
                        pass


# ------------------------------------------------------------------------------ main
def main():
    out = OPT["out"]
    os.makedirs(out, exist_ok=True)

    scene = reset_scene()
    mats = Materials()
    add_lights(scene)
    cam = add_camera(scene)
    parts = build_faceplate(mats)

    if wanted("faceplate"):
        render_faceplate(scene, cam, out)

    if wanted("glass"):
        make_overlay(scene, cam, out, "glass_main", parts["glass_main"], L.glass_rect(L.SCREEN, L.SCREEN_RIM), mats)
        make_overlay(scene, cam, out, "glass_morph", parts["glass_morph"], L.glass_rect(L.MORPH, L.MORPH_RIM), mats)
        make_overlay(scene, cam, out, "glass_preset", parts["glass_preset"], L.glass_rect(L.PRESET, L.PRESET_RIM), mats)

    # ---- sprites: each on its own patch of card, far away from the faceplate
    stage = (1.2, -40.0)
    if wanted("knobs") or wanted("freeze") or wanted("puck"):
        sprite_stage(mats, stage)

    if wanted("knobs"):
        for name, (radius, canvas) in L.SPRITE_KNOBS.items():
            objs = add_knob(name, None, radius, CARD_H, mats, origin=stage)
            render_sprite(scene, cam, out, name, stage, canvas)
            for o in objs:
                bpy.data.objects.remove(o, do_unlink=True)

    if wanted("freeze"):
        r = L.FREEZE_R * S
        dome = [(r, CARD_H), (r, CARD_H + 0.05)] + [(r - s, z) for s, z in bevel_up(0.0, CARD_H + 0.13, 0.07, 8)]
        dome += [(r * 0.55, CARD_H + 0.142), (r * 0.25, CARD_H + 0.148), (0.0001, CARD_H + 0.15)]
        for state, material in (("off", mats.ice_off), ("on", mats.ice_on)):
            key = lathe("freeze_" + state, None, dome, material, cap=True, seg=KNOB_SEG, origin=stage)
            if state == "on":
                # its own light must not wash out the shadow it stands in: the glow is drawn by the plug-in
                key.visible_diffuse = False
                key.visible_glossy = False
            render_sprite(scene, cam, out, "freeze_" + state, stage, L.FREEZE_SPRITE, 260)
            bpy.data.objects.remove(key, do_unlink=True)

    if wanted("puck"):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, radius=0.085, location=(stage[0], stage[1], CARD_H + 0.085))
        puck = bpy.context.active_object
        puck.data.materials.append(mats.puck)
        bpy.ops.object.shade_smooth()
        render_sprite(scene, cam, out, "puck", stage, L.PUCK_SPRITE, 260)
        bpy.data.objects.remove(puck, do_unlink=True)

    if OPT["save"]:
        forget_local_paths(scene)
        bpy.ops.wm.save_as_mainfile(filepath=OPT["save"], compress=True)
        print("saved", OPT["save"])

    if wanted("nebula"):
        build_nebula(scene, cam, out)


main()
