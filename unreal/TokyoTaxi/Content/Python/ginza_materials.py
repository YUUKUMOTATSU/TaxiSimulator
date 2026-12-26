"""Master materials and one instance per entry of materials.json.

The heavier maths sits in Custom (HLSL) nodes; unreal/tests/check_hlsl.py compiles those snippets without the engine.
Collection MPC_Weather: Night 0..1, Wet 0..1, Rain 0..1.
"""
import json
import os

import unreal

ROOT = "/Game/Ginza/Materials"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary

NOISE = """
struct Fn
{
	float H(float3 p) { p = frac(p * 0.3183099 + float3(0.1, 0.17, 0.13)); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
	float N(float3 x)
	{
		float3 i = floor(x), f = frac(x); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1, 0, 0)), f.x), lerp(H(i + float3(0, 1, 0)), H(i + float3(1, 1, 0)), f.x), f.y),
			lerp(lerp(H(i + float3(0, 0, 1)), H(i + float3(1, 0, 1)), f.x), lerp(H(i + float3(0, 1, 1)), H(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
	float F(float3 p, int o) { float a = 0.5, s = 0.0; for (int k = 0; k < o; ++k) { s += a * N(p); p = p * 2.03 + 17.1; a *= 0.5; } return s; }
	float Puddle(float3 p) { return smoothstep(0.49, 0.58, F(float3(p.xy * 0.35 + 3.7, 0.5), 4)); }
};
Fn q;
"""

SURFACE = (NOISE + """
float v = lerp(1.0 + Dirt * 0.12, 1.0 - Dirt * 0.42, smoothstep(0.3, 0.65, q.F(P * 0.7, 4)));
v *= lerp(1.0 + Dirt * 0.08, 1.0 - Dirt * 0.2, smoothstep(0.3, 0.65, q.F(P * 5.0, 4)));
float side = saturate(1.0 - abs(Nz) * 1.4);
v *= 1.0 - Dirt * 0.55 * side * smoothstep(0.45, 0.72, q.F(P * float3(6.0, 6.0, 0.22), 4));
v *= 1.0 - Dirt * 0.35 * side * exp(-max(P.z, 0.0) * 1.6);
float r = Rough + (q.F(P * 2.3, 3) - 0.44) * 0.3 * min(Dirt * 3.0, 1.0);
float up = saturate(Nz * 4.0 - 2.6);
float w = Wet * Soak * up;
float pud = q.Puddle(P) * w;
float3 c = Base * v * lerp(1.0, 0.5, max(w, Wet * Soak * 0.3));
r = lerp(lerp(r, r * 0.42, w), 0.03, pud);
return float4(c, saturate(r));
""", 4, ["Base", "Rough", "P", "Nz", "Dirt", "Wet", "Soak"])

NORMAL = (NOISE + """
float up = saturate(Nz * 4.0 - 2.6);
float w = Wet * Soak * up;
float pud = q.Puddle(P) * w;
float2 g = 0.0;
for (int k = 0; k < 2; ++k)
{
	float2 u = P.xy * (2.6 + k * 1.7) + k * 0.37, c = floor(u);
	float a = q.H(float3(c, k + 0.5)), b = q.H(float3(c, k + 7.5)), e = q.H(float3(c, k + 3.5));
	float t = frac(T * (1.1 + 0.4 * e) + a);
	float2 d = frac(u) - 0.5 - (float2(b, e) - 0.5) * 0.45;
	float l = length(d), s = l - t * 0.42;
	g += d / max(l, 0.001) * sin(s * 70.0) * smoothstep(0.09, 0.0, abs(s)) * (1.0 - t) * (1.0 - t);
}
float3 n = float3(Tex.xy * Bump * (1.0 - pud), max(Tex.z, 0.2));
n.xy += g * 0.22 * Rain * max(pud, w * 0.35);
return normalize(n);
""", 3, ["Tex", "Bump", "P", "Nz", "Wet", "Rain", "Soak", "T"])

RETINT = ("""
float g = dot(Tex, float3(0.2126, 0.7152, 0.0722)) / max(Mean, 0.01);
return lerp(Tex, Color * g, Tint);
""", 3, ["Tex", "Color", "Tint", "Mean"])

FILL = ("return Base * Fill * smoothstep(7.0, 5.5, P.z) * smoothstep(-0.5, 0.0, P.z);", 3, ["Base", "Fill", "P"])

LAMP = ("return Color * Body * lerp(0.12, 1.0, saturate(Glow));", 3, ["Color", "Body", "Glow"])      # a lamp that is off is dark even in the sun
GLOW = ("return Color * Power * Glow * lerp(Day * 3.0, 1.0, Night);", 3, ["Color", "Power", "Glow", "Day", "Night"])

LEAF = (NOISE + """
float k = saturate(q.F(P * 3.0, 3) * 1.2 + (Rnd - 0.5) * 0.3);
return lerp(A, B, k) * lerp(1.0, 0.72, Wet);
""", 3, ["A", "B", "P", "Rnd", "Wet"])

# Marks on the ground: UV.x is how strong, UV.y runs across (0 and 1 the edges). Grain breaks them up; Soft is the share of the width in which they fade.
STAIN = (NOISE + """
float s = saturate(min(UV.y, 1.0 - UV.y) * 2.0 / max(Soft, 0.01));
float g = lerp(1.0, smoothstep(0.28, 0.62, q.F(P * Grain, 4)), Rag);
return saturate(UV.x * smoothstep(0.0, 1.0, s) * g * Alpha);
""", 1, ["UV", "P", "Alpha", "Soft", "Grain", "Rag"])

WIND = ("""
float h = saturate((P.z - 2.0) * 0.25);
float3 a = P * 1.7 + T * float3(1.1, 0.9, 0.7);
float3 o = sin(a) * 0.012 + sin(a.yzx * 4.3 + T * 5.0) * 0.004;
return o * h * 100.0;
""", 3, ["P", "T"])

# Streak positions wrap around the camera in a 22 x 22 x 9 m box; Drift is the car's velocity in m/s. All four corners have to wrap
# together, or a streak is stretched across the whole box for a frame: they share the middle of the streak, which the mesh keeps on a 2 cm grid.
RAIN = ("""
float len = 0.16 + 0.18 * frac(UV.x * 7.13);
float3 pivot = round(float3(P.xy, P.z - UV.y * len) * 50.0) / 50.0;
float3 side = float3(P.xy - pivot.xy, 0.0);
float3 vel = float3(0.6, 0.3, -9.0 - 1.5 * frac(UV.x * 3.7));
float3 box = float3(22.0, 22.0, 9.0);
float3 rel = (pivot + vel * T - Cam) / box;
float3 at = Cam + (frac(rel) - 0.5) * box;
float3 dir = normalize(Drift - vel);
return (at + side + dir * UV.y * len - P) * 100.0;
""", 3, ["P", "UV", "T", "Cam", "Drift"])

DROPS = (NOISE + """
// what a wiper has just cleaned: pivot (cm), axis, where it rests, first and last cm and the angle of its sweep; Wipe is 0..1 over one run there and back
float bare = 0.0;
float3 at[2] = {At0, At1}, ax[2] = {Ax0, Ax1}, to[2] = {To0, To1}, sp[2] = {Sp0, Sp1};
if (Wiped > 0.0) for (int i = 0; i < 2; ++i)
{
	float3 d3 = P - at[i];
	float off = dot(d3, ax[i]);
	d3 -= ax[i] * off;
	float far = length(d3), turn = atan2(dot(d3, cross(ax[i], to[i])), dot(d3, to[i])) / sp[i].z;
	float when = acos(1.0 - 2.0 * saturate(turn)) / 6.2831853, since = min(frac(Wipe - when), frac(Wipe + when));
	float in_ = step(abs(off), 12.0) * step(sp[i].x, far) * step(far, sp[i].y) * step(-0.015, turn) * step(turn, 1.015);
	bare = max(bare, in_ * (1.0 - 0.42 * since));
}
// metres on the pane, from the mesh itself: the texture coordinates of a curved windscreen are squeezed sideways, which turned drops into bars
float2 uv = (abs(N.x) > abs(N.y) ? P.yz : P.xz) * 0.01, g = 0.0;
for (int k = 0; k < 2; ++k)
{
	float2 u = uv * (55.0 + 38.0 * k) + k * 9.1, c = floor(u);
	float a = q.H(float3(c, k + 1.5)), b = q.H(float3(c, k + 5.5)), e = q.H(float3(c, floor(T * 0.35 + a * 7.0) + k));
	float2 d = frac(u) - 0.5 - (float2(a, b) - 0.5) * 0.5;
	float r = 0.10 + 0.22 * e;
	float l = length(d) / r;
	g += step(l, 1.0) * step(lerp(0.45, 1.0, bare), e) * d / r * sqrt(saturate(l));
}
return normalize(float3(g * Rain * Drops * 0.8, 1.0));
""", 3, ["P", "N", "T", "Rain", "Drops", "Wiped", "Wipe", "At0", "At1", "Ax0", "Ax1", "To0", "To1", "Sp0", "Sp1"])

SNIPPETS = dict(SURFACE=SURFACE, NORMAL=NORMAL, RETINT=RETINT, FILL=FILL, LAMP=LAMP, GLOW=GLOW, LEAF=LEAF, WIND=WIND, RAIN=RAIN, DROPS=DROPS)

INSIDE = ("room_", "mannequin", "wood", "carpet", "blind", "cloth_a", "cloth_c", "cloth_e", "cloth_f")
DIALS = ("needle_red", "lcd_back", "dial_white", "seg_", "tell_")            # under the hood of the instruments: not seen again in the windscreen
SOAK = ("asphalt", "paint_white", "paint_yellow", "kerb", "gutter", "paver_", "tactile", "iron", "granite_dark", "soil", "concrete", "pave_", "grass")


class Graph:
    """Small helper around the expression API."""

    def __init__(self, name, **props):
        path = f"{ROOT}/{name}"
        if EAL.does_asset_exist(path):
            self.m = EAL.load_asset(path)
            while MEL.get_num_material_expressions(self.m):                  # one call skips nodes: the engine deletes from the list it walks
                MEL.delete_all_material_expressions(self.m)
        else:
            self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in props.items():
            self.m.set_editor_property(k, v)
        self.y = 0
        self.known = {}

    def node(self, cls, **props):
        self.y += 90
        e = MEL.create_material_expression(self.m, cls, -900, self.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(self, name, v):
        if name not in self.known:
            self.known[name] = self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=v)
        return self.known[name]

    def color(self, name, v=(1, 1, 1)):
        if name not in self.known:
            self.known[name] = self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(v[0], v[1], v[2], 1))
        return self.known[name]

    def weather(self, name):
        if name not in self.known:
            self.known[name] = self.node(unreal.MaterialExpressionCollectionParameter, collection=weather_collection(), parameter_name=name)
        return self.known[name]

    def time(self):
        if "_t" not in self.known:
            self.known["_t"] = self.node(unreal.MaterialExpressionTime)
        return self.known["_t"]

    def metres(self, src):
        """Position in metres as plain floats."""
        t = self.node(unreal.MaterialExpressionTruncateLWC)
        self.link(src, t, "")
        k = self.node(unreal.MaterialExpressionMultiply, const_b=.01)
        self.link(t, k, "A")
        return k

    def position(self):
        if "_p" not in self.known:
            self.known["_p"] = self.metres(self.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS))
        return self.known["_p"]

    def up(self):
        if "_n" not in self.known:
            m = self.node(unreal.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False)
            self.link(self.node(unreal.MaterialExpressionVertexNormalWS), m, "")
            self.known["_n"] = m
        return self.known["_n"]

    def link(self, a, b, pin, out=""):
        if not MEL.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f"{self.m.get_name()}: cannot connect {a.get_name()} to {b.get_name()}.{pin}; inputs are {list(MEL.get_material_expression_input_names(b))}")

    def out(self, a, prop, pin=""):
        if not MEL.connect_material_property(a, pin, prop):
            raise RuntimeError(f"{self.m.get_name()}: cannot connect {a.get_name()} to {prop}")

    def code(self, snippet, **inputs):
        src, size, names = snippet
        e = self.node(unreal.MaterialExpressionCustom, code=src, output_type=[None, unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT4][size])
        pins = []
        for n in names:
            c = unreal.CustomInput()
            c.set_editor_property("input_name", n)
            pins.append(c)
        e.set_editor_property("inputs", pins)
        for n in names:
            self.link(inputs[n][0], e, n, inputs[n][1])
        return e

    def mask(self, a, rgba):
        m = self.node(unreal.MaterialExpressionComponentMask, r="r" in rgba, g="g" in rgba, b="b" in rgba, a="a" in rgba)
        self.link(a, m, "")
        return m

    def done(self, *more):
        for use in (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, *more):      # a game started without the editor cannot add these itself: it shows grey squares
            MEL.set_material_usage(self.m, use)
        MEL.recompile_material(self.m)
        EAL.save_loaded_asset(self.m)
        return self.m


def weather_collection():
    path = f"{ROOT}/MPC_Weather"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    c = unreal.AssetToolsHelpers.get_asset_tools().create_asset("MPC_Weather", ROOT, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    o = []
    for n in ("Night", "Wet", "Rain"):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", n)
        p.set_editor_property("default_value", 0.0)
        o.append(p)
    c.set_editor_property("scalar_parameters", o)
    EAL.save_loaded_asset(c)
    return c


MP = unreal.MaterialProperty


def solid(name, photo=False, coat=False):
    g = Graph(name, shading_model=unreal.MaterialShadingModel.MSM_CLEAR_COAT if coat else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    base, tex = g.color("Color"), g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 0))
    rough, bump = g.scalar("Rough", .6), g.scalar("Bump", .3)
    if photo:
        uv = g.node(unreal.MaterialExpressionTextureCoordinate)
        k = g.node(unreal.MaterialExpressionDivide)
        g.link(uv, k, "A"), g.link(g.scalar("Tile", 2.0), k, "B")

        def sample(n, default, kind):
            t = g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=n, texture=EAL.load_asset(default), sampler_type=kind)
            g.link(k, t, "UVs")
            return t
        d = sample("Diffuse", "/Engine/EngineMaterials/DefaultDiffuse", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        n = sample("Normal", "/Engine/EngineMaterials/DefaultNormal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        r = sample("Roughness", "/Engine/EngineMaterials/DefaultDiffuse", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        base = g.code(RETINT, Tex=(d, "RGB"), Color=(base, ""), Tint=(g.scalar("Tint", .5), ""), Mean=(g.scalar("Mean", .2), ""))
        tex = n
        mix = g.node(unreal.MaterialExpressionLinearInterpolate, const_alpha=.6)
        lin = g.node(unreal.MaterialExpressionPower, const_exponent=.4545)  # the map is read through a colour sampler
        g.link(r, lin, "Base", "R")
        g.link(rough, mix, "A"), g.link(lin, mix, "B")
        rough = mix
    w = dict(P=(g.position(), ""), Nz=(g.up(), ""), Wet=(g.weather("Wet"), ""), Soak=(g.scalar("Soak", 0), ""))
    s = g.code(SURFACE, Base=(base, ""), Rough=(rough, ""), Dirt=(g.scalar("Dirt", .2), ""), **w)
    c = g.mask(s, "rgb")
    g.out(c, MP.MP_BASE_COLOR), g.out(g.mask(s, "a"), MP.MP_ROUGHNESS), g.out(g.scalar("Metal", 0), MP.MP_METALLIC), g.out(g.scalar("Spec", .5), MP.MP_SPECULAR)
    g.out(g.code(NORMAL, Tex=(tex, "RGB" if photo else ""), Bump=(bump, ""), Rain=(g.weather("Rain"), ""), T=(g.time(), ""), **w), MP.MP_NORMAL)
    g.out(g.code(FILL, Base=(c, ""), Fill=(g.scalar("Fill", 0), ""), P=(g.position(), "")), MP.MP_EMISSIVE_COLOR)
    return g.done()


def light(name):
    g = Graph(name)
    k = g.code(LAMP, Color=(g.color("Color"), ""), Body=(g.scalar("Base", .75), ""), Glow=(g.scalar("Glow", 1), ""))
    g.out(k, MP.MP_BASE_COLOR), g.out(g.scalar("Rough", .35), MP.MP_ROUGHNESS)
    e = g.code(GLOW, Color=(g.color("Color"), ""), Power=(g.scalar("Power", 500), ""), Glow=(g.scalar("Glow", 1), ""), Day=(g.scalar("Day", 1), ""), Night=(g.weather("Night"), ""))
    m = g.node(unreal.MaterialExpressionMultiply)
    g.link(e, m, "A"), g.link(g.scalar("Mirrored", 1), m, "B")
    w = g.node(unreal.MaterialExpressionRayTracingQualitySwitch)
    g.link(e, w, "Normal"), g.link(m, w, "RayTraced")
    g.out(w, MP.MP_EMISSIVE_COLOR)
    return g.done()


def glass(name):
    g = Graph(name, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_THIN_TRANSLUCENT, two_sided=True,
              translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    k = g.node(unreal.MaterialExpressionMultiply)
    g.link(g.color("Transmit"), k, "A")
    one = g.node(unreal.MaterialExpressionOneMinus)
    g.link(g.scalar("Alpha", .1), one, "")
    g.link(one, k, "B")
    t = g.node(unreal.MaterialExpressionThinTranslucentMaterialOutput)
    g.link(k, t, "TransmittanceColor")
    g.out(g.color("Color"), MP.MP_BASE_COLOR), g.out(g.scalar("Rough", .02), MP.MP_ROUGHNESS)
    g.out(g.scalar("Milk", .02), MP.MP_OPACITY)
    g.out(g.node(unreal.MaterialExpressionConstant, r=.5), MP.MP_SPECULAR)
    e = g.node(unreal.MaterialExpressionMultiply)
    g.link(g.color("Color"), e, "A"), g.link(g.scalar("Glow", 0), e, "B")
    g.out(e, MP.MP_EMISSIVE_COLOR)
    n = g.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    g.link(g.node(unreal.MaterialExpressionVertexNormalWS), n, "")
    g.out(g.code(DROPS, P=(g.node(unreal.MaterialExpressionLocalPosition), ""), N=(n, ""), T=(g.time(), ""), Rain=(g.weather("Rain"), ""), Drops=(g.scalar("Drops", 0), ""),
                 Wiped=(g.scalar("Wiped", 0), ""), Wipe=(g.scalar("Wipe", 0), ""), **{k + i: (g.color(k + i, (0, 0, 1)), "") for k in ("At", "Ax", "To", "Sp") for i in "01"}), MP.MP_NORMAL)
    return g.done()


def leaf(name):
    g = Graph(name, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, two_sided=True)
    c = g.code(LEAF, A=(g.color("Color"), ""), B=(g.color("Color2"), ""), P=(g.position(), ""), Rnd=(g.node(unreal.MaterialExpressionPerInstanceRandom), ""), Wet=(g.weather("Wet"), ""))
    g.out(c, MP.MP_BASE_COLOR), g.out(c, MP.MP_SUBSURFACE_COLOR), g.out(g.scalar("Rough", .45), MP.MP_ROUGHNESS)
    g.out(g.code(WIND, P=(g.position(), ""), T=(g.time(), "")), MP.MP_WORLD_POSITION_OFFSET)
    return g.done()


def stain(name):
    """Something that has soaked into what lies under it: a decal made of flat pieces of mesh."""
    g = Graph(name, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    g.out(g.color("Color"), MP.MP_BASE_COLOR)
    g.out(g.code(STAIN, UV=(g.node(unreal.MaterialExpressionTextureCoordinate), ""), P=(g.position(), ""), Alpha=(g.scalar("Alpha", .5), ""), Soft=(g.scalar("Soft", 1), ""), Grain=(g.scalar("Grain", 3), ""), Rag=(g.scalar("Rag", .5), "")), MP.MP_OPACITY)
    return g.done()


def mirror(name):
    """Glass that shows a picture taken from behind it: the game sets View (a render target) and Gain (back to cd/m2)."""
    path = f"{ROOT}/RT_{name}"
    t = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(f"RT_{name}", ROOT, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    t.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    t.set_editor_property("srgb", False)
    EAL.save_loaded_asset(t)
    g = Graph(name, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    s = g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="View", texture=t, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    k = g.node(unreal.MaterialExpressionMultiply)
    g.link(s, k, "A", "RGB"), g.link(g.scalar("Gain", 1), k, "B")
    g.out(k, MP.MP_EMISSIVE_COLOR)
    return g.done()


def rain(name):
    g = Graph(name, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT, two_sided=True,
              translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    cam = g.metres(g.node(unreal.MaterialExpressionCameraPositionWS))
    g.out(g.code(RAIN, P=(g.position(), ""), UV=(g.node(unreal.MaterialExpressionTextureCoordinate), ""), T=(g.time(), ""), Cam=(cam, ""), Drift=(g.mask(g.color("Drift", (0, 0, 0)), "rgb"), "")), MP.MP_WORLD_POSITION_OFFSET)
    g.out(g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(.75, .8, .85, 0)), MP.MP_BASE_COLOR)
    # invisible close to the eye (inside the car) and when dry
    d = g.node(unreal.MaterialExpressionPixelDepth)
    s = g.node(unreal.MaterialExpressionCustom, code="return Rain * 0.28 * smoothstep(Near, Near + 150.0, D);", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for n in ("D", "Rain", "Near"):
        c = unreal.CustomInput()
        c.set_editor_property("input_name", n)
        pins.append(c)
    s.set_editor_property("inputs", pins)
    g.link(d, s, "D"), g.link(g.weather("Rain"), s, "Rain"), g.link(g.scalar("Near", 60), s, "Near")
    g.out(s, MP.MP_OPACITY)
    return g.done()


def texture(path, kind):
    """Import one jpg; returns the texture."""
    name = f"T_{os.path.basename(os.path.dirname(path))}_{os.path.splitext(os.path.basename(path))[0]}"
    dest = f"{ROOT}/Textures"
    if not EAL.does_asset_exist(f"{dest}/{name}"):
        t = unreal.AssetImportTask()
        for k, v in dict(filename=path, destination_path=dest, destination_name=name, automated=True, save=False, replace_existing=True).items():
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    x = EAL.load_asset(f"{dest}/{name}")
    if kind == "Normal":
        x.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        x.set_editor_property("srgb", False)
        x.set_editor_property("flip_green_channel", True)                # Poly Haven's nor_gl points the other way
    EAL.save_loaded_asset(x)
    return x


def build(folder):
    """folder: output of tools/ginza/export.py, with textures/ (tools/ginza/fetch.py) next to materials.json or one level up."""
    table = json.load(open(os.path.join(folder, "materials.json"), encoding="utf-8"))
    tex = os.path.join(folder, "textures")
    if not os.path.isdir(tex):
        tex = os.path.join(os.path.dirname(os.path.abspath(folder)), "textures")
    means = {}
    if os.path.exists(os.path.join(tex, "means.json")):
        means = json.load(open(os.path.join(tex, "means.json")))
    weather_collection()
    M = dict(solid=solid("M_Solid"), photo=solid("M_Photo", photo=True), coat=solid("M_Coat", coat=True), light=light("M_Light"), glass=glass("M_Glass"), leaf=leaf("M_Leaf"), rain=rain("M_Rain"), mirror=mirror("M_Mirror"), stain=stain("M_Stain"))
    out = {}
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, p in table.items():
        kind = p["kind"]
        files = {}
        if kind == "solid":
            if p.get("tex") in means:
                kind = "photo"
                files = {k: os.path.join(tex, p["tex"], s + ".jpg") for k, s in (("Diffuse", "diff"), ("Normal", "nor_gl"), ("Roughness", "rough"))}
            elif p.get("coat", 0) > .5:
                kind = "coat"
        if name == "rain":
            kind = "rain"
        path = f"{ROOT}/MI_{name}"
        mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(f"MI_{name}", ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, M[kind])
        MEL.clear_all_material_instance_parameters(mi)

        def num(k, v):
            MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))

        def col(k, v):
            MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1))
        if kind in ("solid", "photo", "coat"):
            col("Color", p["color"]), num("Rough", p["rough"]), num("Metal", p["metal"]), num("Dirt", p["dirt"]), num("Bump", min(p["bump"] * 1.6, 1.5) if kind == "photo" else 0)
            num("Soak", 1 if name.startswith(SOAK) else 0)
            num("Fill", 95 if name.startswith(INSIDE) else 0), num("Spec", p.get("spec", .5))
            if kind == "photo":
                num("Tile", p["scale"]), num("Tint", p["tint"]), num("Mean", means[p["tex"]])
                for k, f in files.items():
                    MEL.set_material_instance_texture_parameter_value(mi, k, texture(f, k))
        elif kind == "light":
            col("Color", p["color"]), num("Power", p["power"]), num("Day", p["day"]), num("Mirrored", 0.03 if name.startswith(DIALS) else 1), num("Base", p.get("base", .75)), num("Rough", p.get("rough", .35))
        elif kind == "glass":
            col("Transmit", [c ** .5 for c in p["color"]]), num("Alpha", p["alpha"]), num("Rough", max(p["rough"], .015)), num("Milk", .55 if p["rough"] > .2 else .02 + p["alpha"] * .05)
            col("Color", p["color"] if name.startswith(("amber", "tail")) else [c * .08 for c in p["color"]])
            num("Drops", 1 if name.startswith("car_glass") else 0)
        elif kind == "stain":
            col("Color", p["color"])
            for k in ("alpha", "soft", "grain", "rag"):
                num(k.capitalize(), p[k])
        elif kind == "leaf":
            col("Color", p["color"]), col("Color2", p["color2"]), num("Rough", p["rough"])
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi)
        out[name] = mi
    return out
