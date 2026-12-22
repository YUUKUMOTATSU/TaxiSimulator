"""Blender look-dev: materials, sun/sky or night rig, camera, path-traced stills."""
import math
import os

import bpy

from materials import MAT

TEX = os.environ.get("GINZA_TEX", "")


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def _maps(tex):
    o = {}
    d = os.path.join(TEX, tex) if TEX and tex else ""
    if d and os.path.isdir(d):
        for f in os.listdir(d):
            for k in ("diff", "nor_gl", "rough", "ao"):
                if f"_{k}_" in f or f.startswith(k + "."):
                    o[k] = os.path.join(d, f)
    return o


def material(name, night=False, wet=0.0):
    p = MAT.get(name) or dict(kind="solid", color=[1, 0, 1], rough=.5, metal=0, tex=None, scale=1, dirt=0, bump=0, tint=0, coat=0)
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    N, K = nt.nodes.new, nt.links.new
    out = N("ShaderNodeOutputMaterial")
    if p["kind"] == "light":
        e = N("ShaderNodeBsdfPrincipled")
        e.inputs["Base Color"].default_value = (*[c * .75 for c in p["color"]], 1)
        e.inputs["Roughness"].default_value = .35
        e.inputs["Emission Color"].default_value = (*p["color"], 1)
        e.inputs["Emission Strength"].default_value = p["power"] * (1e-2 if night else 2.4e-4 * p["day"])
        K(e.outputs[0], out.inputs[0])
        return m
    if p["kind"] == "glass":
        fr, gl, tr, mx = N("ShaderNodeFresnel"), N("ShaderNodeBsdfGlossy"), N("ShaderNodeBsdfTransparent"), N("ShaderNodeMixShader")
        ge, io = N("ShaderNodeNewGeometry"), N("ShaderNodeMix")          # thin sheet: same reflection from either side
        K(ge.outputs["Backfacing"], io.inputs[0])
        io.inputs[2].default_value, io.inputs[3].default_value = 1.52, 1 / 1.52
        K(io.outputs[0], fr.inputs["IOR"])
        gl.inputs["Roughness"].default_value = p["rough"]
        c = p["color"]
        a = p["alpha"]
        tr.inputs["Color"].default_value = (*[(1 - a) * (x ** .5 * a + 1 - a) for x in c], 1)
        k = N("ShaderNodeMath")
        k.operation = "MULTIPLY_ADD"
        k.inputs[1].default_value, k.inputs[2].default_value = 1.6, 0.02 + a * .16
        k.use_clamp = True
        K(fr.outputs[0], k.inputs[0])
        K(k.outputs[0], mx.inputs[0])
        K(tr.outputs[0], mx.inputs[1])
        K(gl.outputs[0], mx.inputs[2])
        K(mx.outputs[0], out.inputs[0])
        return m
    b = N("ShaderNodeBsdfPrincipled")
    K(b.outputs[0], out.inputs[0])
    if p["kind"] == "leaf":
        oi = N("ShaderNodeObjectInfo")
        no = N("ShaderNodeTexNoise")
        no.inputs["Scale"].default_value = 3.0
        ge = N("ShaderNodeNewGeometry")
        K(ge.outputs["Position"], no.inputs["Vector"])
        mx = N("ShaderNodeMix")
        mx.data_type = "RGBA"
        K(no.outputs[0], mx.inputs[0])
        mx.inputs[6].default_value, mx.inputs[7].default_value = (*p["color"], 1), (*p["color2"], 1)
        K(mx.outputs[2], b.inputs["Base Color"])
        b.inputs["Roughness"].default_value = p["rough"]
        t = N("ShaderNodeBsdfTranslucent")
        K(mx.outputs[2], t.inputs["Color"])
        ms = N("ShaderNodeMixShader")
        ms.inputs[0].default_value = .35
        K(b.outputs[0], ms.inputs[1])
        K(t.outputs[0], ms.inputs[2])
        K(ms.outputs[0], out.inputs[0])
        return m
    b.inputs["Metallic"].default_value = p["metal"]
    b.inputs["Coat Weight"].default_value = p["coat"]
    b.inputs["Coat Roughness"].default_value = .03
    ge, tc = N("ShaderNodeNewGeometry"), N("ShaderNodeTexCoord")

    def noise(scale, detail=4, stretch=None, vec=None):
        n = N("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value = scale, detail
        v = vec or ge.outputs["Position"]
        if stretch:
            mp = N("ShaderNodeMapping")
            mp.inputs["Scale"].default_value = stretch
            K(v, mp.inputs["Vector"])
            v = mp.outputs[0]
        K(v, n.inputs["Vector"])
        return n.outputs[0]

    def ramp(x, a, b_, lo, hi):
        r = N("ShaderNodeMapRange")
        r.inputs[1].default_value, r.inputs[2].default_value, r.inputs[3].default_value, r.inputs[4].default_value = a, b_, lo, hi
        K(x, r.inputs[0])
        return r.outputs[0]

    def math_(op, a, c):
        n = N("ShaderNodeMath")
        n.operation = op
        for i, v in enumerate((a, c)):
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                K(v, n.inputs[i])
        return n.outputs[0]
    maps = _maps(p["tex"])
    col, rough, nor = None, None, None
    if maps.get("diff"):
        mp = N("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = [1 / p["scale"]] * 3
        K(tc.outputs["UV"], mp.inputs["Vector"])

        def tex(k, data):
            t = N("ShaderNodeTexImage")
            t.image = bpy.data.images.load(maps[k], check_existing=True)
            if data:
                t.image.colorspace_settings.name = "Non-Color"
            K(mp.outputs[0], t.inputs[0])
            return t.outputs[0]
        c = tex("diff", False)
        bw = N("ShaderNodeRGBToBW")                      # retint: keep the photo's detail, take our colour
        K(c, bw.inputs[0])
        import numpy as np
        im = bpy.data.images.load(maps["diff"], check_existing=True)
        px = np.empty(len(im.pixels), np.float32)
        im.pixels.foreach_get(px)
        mean = float((px.reshape(-1, 4)[::97, :3] @ [.2126, .7152, .0722]).mean())
        g = math_("DIVIDE", bw.outputs[0], max(mean, .01))
        vm = N("ShaderNodeVectorMath")
        vm.operation = "SCALE"
        vm.inputs[0].default_value = p["color"]
        K(g, vm.inputs["Scale"])
        mx = N("ShaderNodeMix")
        mx.data_type = "RGBA"
        mx.inputs[0].default_value = p["tint"]
        K(c, mx.inputs[6])
        K(vm.outputs[0], mx.inputs[7])
        col = mx.outputs[2]
        if maps.get("rough"):
            rough = math_("MULTIPLY", tex("rough", True), 1.0)
            rough = math_("ADD", math_("MULTIPLY", rough, .6), p["rough"] * .4)
        if maps.get("nor_gl"):
            nm = N("ShaderNodeNormalMap")
            nm.inputs["Strength"].default_value = p["bump"] * 1.6
            K(tex("nor_gl", True), nm.inputs["Color"])
            nor = nm.outputs[0]
    if col is None:
        rgb = N("ShaderNodeRGB")
        rgb.outputs[0].default_value = (*p["color"], 1)
        col = rgb.outputs[0]
    # weathering: blotches, vertical streaks, grime near the ground
    d = p["dirt"]
    if d > .02:
        v = ramp(noise(.7, 5), .3, .75, 1 + d * .12, 1 - d * .42)
        v = math_("MULTIPLY", v, ramp(noise(5, 6), .3, .7, 1 + d * .08, 1 - d * .2))
        st = ramp(noise(1.0, 5, (6, 6, .22)), .45, .8, 1.0, 1 - d * .55)
        v = math_("MULTIPLY", v, st)
        hs = N("ShaderNodeVectorMath")
        hs.operation = "SCALE"
        K(col, hs.inputs[0])
        K(v, hs.inputs["Scale"])
        col = hs.outputs[0]
        r = rough if rough is not None else p["rough"]
        rough = math_("ADD", r, ramp(noise(2.3, 5), .3, .7, -.12 * min(d * 3, 1), .12 * min(d * 3, 1)))
    if nor is None and p["bump"] > .06:
        bp = N("ShaderNodeBump")
        bp.inputs["Strength"].default_value, bp.inputs["Distance"].default_value = p["bump"] * .35, .003
        K(noise(140, 3), bp.inputs["Height"])
        nor = bp.outputs[0]
    if wet > 0 and name in WETTABLE:
        pud = ramp(noise(.35, 4), .42, .62, 1.0, 0.0)
        r = rough if rough is not None else p["rough"]
        rough = math_("ADD", math_("MULTIPLY", r, math_("SUBTRACT", 1.0, math_("ADD", math_("MULTIPLY", pud, .42 * wet), .52 * wet))), .015)
        hs = N("ShaderNodeVectorMath")
        hs.operation = "SCALE"
        K(col, hs.inputs[0])
        hs.inputs["Scale"].default_value = 1 - .5 * wet
        col = hs.outputs[0]
        b.inputs["Specular IOR Level"].default_value = .5
    K(col, b.inputs["Base Color"])
    if rough is not None:
        K(rough, b.inputs["Roughness"])
    else:
        b.inputs["Roughness"].default_value = p["rough"]
    if nor is not None:
        K(nor, b.inputs["Normal"])
    return m


WETTABLE = {"asphalt", "asphalt_new", "asphalt_red", "paint_white", "paint_yellow", "kerb", "gutter", "paver_light", "paver_mid", "paver_dark", "tactile", "iron"}


def shade_all(night=False, wet=0.0):
    for m in list(bpy.data.materials):
        material(m.name, night, wet)


def world(hour=15.0, north=40.91, night=False, cloud=0.0):
    """Sun for early November in Tokyo; the scene's +x axis points `north` degrees east of north."""
    w = bpy.data.worlds.new("w")
    bpy.context.scene.world = w
    w.use_nodes = True
    nt = w.node_tree
    bg = nt.nodes.get("Background") or nt.nodes.new("ShaderNodeBackground")
    if night:
        bg.inputs[0].default_value = (.030, .034, .052, 1)
        bg.inputs[1].default_value = .35
        return
    lat, dec = math.radians(35.67), math.radians(-14.5)
    h = math.radians((hour - 11.4) * 15)
    alt = math.asin(math.sin(lat) * math.sin(dec) + math.cos(lat) * math.cos(dec) * math.cos(h))
    az = math.atan2(math.sin(h), math.cos(h) * math.sin(lat) - math.tan(dec) * math.cos(lat)) + math.pi     # from north, clockwise
    a = math.radians(north) - az                                                                             # angle from +x, counter-clockwise
    d = (math.cos(alt) * math.cos(a), math.cos(alt) * math.sin(a), math.sin(alt))
    sky = nt.nodes.new("ShaderNodeTexSky")
    for t in ("MULTIPLE_SCATTERING", "NISHITA", "SINGLE_SCATTERING"):
        try:
            sky.sky_type = t
            break
        except TypeError:
            pass
    sky.sun_disc = False
    sky.sun_elevation = alt
    sky.sun_rotation = math.atan2(d[0], d[1])
    nt.links.new(sky.outputs[0], bg.inputs[0])
    bg.inputs[1].default_value = .11
    from mathutils import Vector
    l = bpy.data.lights.new("sun", "SUN")
    l.energy, l.angle, l.color = 4.2 * (1 - cloud), math.radians(.55 + cloud * 20), (1, .93, .83)
    o = bpy.data.objects.new("sun", l)
    o.rotation_euler = Vector(d).to_track_quat("Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)


def lamps(items):
    """Real light sources next to the glowing surfaces; lumens as in the exported list."""
    from mathutils import Vector
    for i, l in enumerate(items):
        k = {"point": "POINT", "spot": "SPOT", "rect": "AREA"}[l["kind"]]
        d = bpy.data.lights.new(f"l{i}", k)
        d.color = l["color"]
        d.energy = l["lumens"] / 683 * 6.0
        if k == "AREA":
            d.shape, d.size, d.size_y = "RECTANGLE", l["size"][0], l["size"][1]
        else:
            d.shadow_soft_size = l.get("radius", .1)
        if k == "SPOT":
            d.spot_size, d.spot_blend = math.radians(l["angle"] * 2), .6
        o = bpy.data.objects.new(f"l{i}", d)
        o.location = l["pos"]
        if "dir" in l:
            o.rotation_euler = Vector(l["dir"]).to_track_quat("-Z", "Y").to_euler()
        bpy.context.scene.collection.objects.link(o)


def camera(eye, at, fov=60, dof=None):
    from mathutils import Vector
    c = bpy.data.cameras.new("cam")
    c.sensor_fit, c.angle = "HORIZONTAL", math.radians(fov)
    c.clip_start = .05
    o = bpy.data.objects.new("cam", c)
    o.location = eye
    o.rotation_euler = (Vector(at) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)
    bpy.context.scene.camera = o


def shoot(path, w=960, h=540, spp=48, exposure=0.0, bounces=6):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    c = s.cycles
    c.device, c.samples, c.use_denoising = "CPU", spp, True
    c.use_adaptive_sampling, c.adaptive_threshold = True, .03
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transmission_bounces, c.transparent_max_bounces = bounces, 3, 4, 4, 16
    c.caustics_reflective = c.caustics_refractive = False
    c.sample_clamp_indirect = 4
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = w, h, 100
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    s.view_settings.exposure = exposure
    s.render.image_settings.file_format = "PNG"
    s.render.filepath = path
    bpy.ops.render.render(write_still=True)
