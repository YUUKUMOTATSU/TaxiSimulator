"""Turns the output of tools/ginza/export.py into /Game/Ginza/Ginza, or into the level of another area (/Game/Mihama/Mihama).

Run by unreal/build.ps1 (UnrealEditor-Cmd ... -run=pythonscript) or from the editor's Python console:
    import build_level; build_level.main()
Environment: GINZA_OUT = folder with meshes/, level.json, materials.json (default <project>/Import).
             GINZA_ONLY = comma separated mesh names to re-import; everything else is kept.
Meshes whose content changed since their last import are imported again (GINZA_OUT/imported.json).
"""
import json
import math
import os
import shutil
import time

import unreal

import ginza_materials

NAME, MESH, TEMP, LEVEL = "Ginza", "/Game/Ginza/Meshes", "/Game/Ginza/_in", "/Game/Ginza/Ginza"      # set again by main() for other areas
LEAVES = ("leaf", "palm", "hedge", "grass_blade", "weed")
EAL = unreal.EditorAssetLibrary


def log(*a):
    unreal.log("[ginza] " + " ".join(str(x) for x in a))


def folder():
    return os.environ.get("GINZA_OUT") or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Import")


def pos(p):
    """Slice metres to Unreal centimetres (y flips: left becomes right)."""
    return unreal.Vector(p[0] * 100, -p[1] * 100, p[2] * 100)


def yaw(deg):
    return unreal.Rotator(roll=0, pitch=0, yaw=-deg)


# ------------------------------------------------------------------- meshes
def pipeline():
    path = f"{TEMP}/Pipeline"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    p = EAL.duplicate_asset("/Interchange/Pipelines/DefaultAssetsPipeline", path)
    if p is None:
        raise RuntimeError("Interchange's default asset pipeline was not found; is the Interchange Framework plugin enabled?")
    p.set_editor_property("use_source_name_for_asset", True)
    c = p.get_editor_property("common_meshes_properties")
    c.set_editor_property("recompute_normals", False)
    c.set_editor_property("recompute_tangents", True)
    c.set_editor_property("use_full_precision_u_vs", True)
    c.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    m = p.get_editor_property("mesh_pipeline")
    m.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL)
    m.set_editor_property("collision", False)
    m.set_editor_property("generate_lightmap_u_vs", False)
    t = p.get_editor_property("material_pipeline")
    t.set_editor_property("import_materials", False)
    t.get_editor_property("texture_pipeline").set_editor_property("import_textures", False)
    return p


def bring(p, file, name, nanite):
    """Import one .glb and move the static mesh to its final path."""
    p.get_editor_property("mesh_pipeline").set_editor_property("build_nanite", nanite)
    a = unreal.ImportAssetParameters()
    a.set_editor_property("is_automated", True)
    a.set_editor_property("replace_existing", True)
    a.set_editor_property("override_pipelines", [unreal.SoftObjectPath(p.get_path_name())])
    m = unreal.InterchangeManager.get_interchange_manager_scripted()
    dest = f"{TEMP}/{name}"
    m.import_asset(dest, unreal.InterchangeManager.create_source_data(file), a)
    for path in EAL.list_assets(dest, True):
        o = EAL.load_asset(path)
        if isinstance(o, unreal.StaticMesh):
            to = f"{MESH}/{name}"
            if EAL.does_asset_exist(to):
                EAL.delete_asset(to)
            EAL.rename_loaded_asset(o, to)
            return EAL.load_asset(to)
    raise RuntimeError(f"{file}: no static mesh came out of the import")


def orientation(p, out):
    """Turn the import until the asymmetric probe lands as x forward, y right, z up, in centimetres."""
    want = (0, -200, 0, 300, 0, 100)
    got = None
    for r in ((0, 0, 0), (0, 0, 90), (0, 0, 180), (0, 0, 270), (90, 0, 0), (-90, 0, 0), (90, 0, 90), (90, 0, 180), (90, 0, 270), (-90, 0, 90), (-90, 0, 180), (-90, 0, 270)):
        p.set_editor_property("import_offset_rotation", unreal.Rotator(roll=r[0], pitch=r[1], yaw=r[2]))
        b = bring(p, os.path.join(out, "meshes", "probe.glb"), "probe", False).get_bounding_box()
        got = (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)
        if all(abs(x - y) < 1 for x, y in zip(got, want)):
            log("import orientation", r)
            return
        if max(abs(x) for x in got) < 10:
            raise RuntimeError(f"glTF units arrive wrongly scaled: {got}")
    raise RuntimeError(f"no rotation maps the glTF axes to Unreal's (mirrored?); last bounds {got}")


def meshes(out, data, mats):
    only = {x for x in os.environ.get("GINZA_ONLY", "").split(",") if x}
    book, done = os.path.join(out, "imported.json"), {}
    if os.path.exists(book):
        done = json.load(open(book))

    def old(m):
        return not EAL.does_asset_exist(f"{MESH}/{m['mesh']}") or done.get(m["mesh"], m.get("hash")) != m.get("hash")
    todo = [m for m in data["meshes"] if m["mesh"] != "probe" and (m["mesh"] in only if only else old(m))]
    for m in data["meshes"]:
        if m not in todo and m["mesh"] != "probe" and not only:
            done[m["mesh"]] = m.get("hash")
    if todo:
        p = pipeline()
        orientation(p, out)
        t = time.time()
        with unreal.ScopedSlowTask(len(todo), "Importing meshes") as bar:
            bar.make_dialog(True)
            for i, m in enumerate(todo):
                if bar.should_cancel():
                    raise RuntimeError("cancelled")
                bar.enter_progress_frame(1, f"{m['mesh']} ({m['tris']:,} triangles)")
                finish(bring(p, os.path.join(out, "meshes", m["mesh"] + ".glb"), m["mesh"], nanite(m)), m, mats, True)
                done[m["mesh"]] = m.get("hash")
                if i % 25 == 24:
                    log(f"{i + 1}/{len(todo)} meshes, {time.time() - t:.0f} s")
                    unreal.SystemLibrary.collect_garbage()
        EAL.delete_directory(TEMP)
    names = {m["mesh"] for m in data["meshes"]}
    for path in [] if only else EAL.list_assets(MESH, False):            # meshes of an earlier export that no longer exist
        n = path.split("/")[-1].split(".")[0]
        if n not in names:
            EAL.delete_asset(path)
            done.pop(n, None)
            log("removed", n)
    json.dump(done, open(book, "w"))
    for m in data["meshes"]:                                             # materials may have changed on their own
        if m["mesh"] != "probe" and m not in todo:
            finish(EAL.load_asset(f"{MESH}/{m['mesh']}"), m, mats)


def nanite(m):
    return not m["glass"] and m["kind"] in ("city", "street", "props", "car")


def finish(mesh, m, mats, fresh=False):
    b = mesh.get_bounding_box()                                          # exact only right after the import: later it also holds the vertices of Nanite's coarse levels
    want = (m["min"][0], -m["max"][1], m["min"][2], m["max"][0], -m["min"][1], m["max"][2])
    got = (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)
    if fresh and any(abs(g - w * 100) > 3 for g, w in zip(got, want)):
        unreal.log_warning(f"[ginza] {m['mesh']}: bounds {got} differ from the source {want}")
    slots = []
    for i, s in enumerate(mesh.get_editor_property("static_materials")):   # every s is a copy: collect them and write the list back
        n = str(s.get_editor_property("material_slot_name"))
        if n not in mats:                                                # fall back to the order of the primitives
            n = m["mats"][i] if i < len(m["mats"]) else n
        if n in mats:
            s.set_editor_property("material_slot_name", n)
            s.set_editor_property("material_interface", mats[n])
        else:
            unreal.log_warning(f"[ginza] {m['mesh']}: no material for slot {n}")
        slots.append(s)
    mesh.set_editor_property("static_materials", slots)
    lost = [str(s.get_editor_property("material_slot_name")) for i, s in enumerate(slots) if mesh.get_material(i) != s.get_editor_property("material_interface")]
    if lost:
        raise RuntimeError(f"{m['mesh']}: materials did not stick: {lost}")
    if fresh and nanite(m) and NAME != "Ginza" and any(x.startswith(LEAVES) for x in m["mats"]):
        s = mesh.get_editor_property("nanite_settings")                  # else the crowns get thin with distance
        s.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
        mesh.set_editor_property("nanite_settings", s)
    if fresh and nanite(m) and NAME == "School":                         # letters on the dials are 0.3 mm thin; by itself Nanite rounds a car to 0.6 mm
        s = mesh.get_editor_property("nanite_settings")
        s.set_editor_property("position_precision", 8)
        mesh.set_editor_property("nanite_settings", s)
    if m["kind"] == "collision":
        mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    EAL.save_loaded_asset(mesh)


# -------------------------------------------------------------------- level
CROWD = 100                                                              # from this many copies on, a prop is placed as instances
BLOCK = 120.0                                                            # metres; the copies are split into squares so that far ones can be skipped


def many(act, name, items):
    """One actor per square with all copies of a prop in it."""
    mesh, squares = EAL.load_asset(f"{MESH}/{name}"), {}
    for i in items:
        squares.setdefault((math.floor(i["pos"][0] / BLOCK), math.floor(i["pos"][1] / BLOCK)), []).append(i)
    for (u, v), g in sorted(squares.items()):
        a = act.spawn_actor_from_class(unreal.GinzaInstances, pos(((u + .5) * BLOCK, (v + .5) * BLOCK, 0)), unreal.Rotator())
        a.set_actor_label(f"{name}_{u}_{v}")
        a.set_folder_path("Props/Many")
        c = a.get_component_by_class(unreal.InstancedStaticMeshComponent)
        c.set_static_mesh(mesh)
        c.set_collision_profile_name("NoCollision")
        c.set_editor_property("world_position_offset_disable_distance", 9000)      # wind far away costs shadows and is not seen
        if name.endswith("_glass"):
            c.set_editor_property("cast_shadow", False)
        c.add_instances([unreal.Transform(pos(i["pos"]), yaw(i["yaw"]), unreal.Vector(i["scale"], i["scale"], i["scale"])) for i in g], False, True)
        if c.get_instance_count() != len(g):
            raise RuntimeError(f"{name}: {c.get_instance_count()} of {len(g)} copies were placed")


def unlit(name):
    """The lamp material `name` with its light off."""
    root = ginza_materials.ROOT
    path = f"{root}/MI_{name}_dark"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f"MI_{name}_dark", root, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(m, EAL.load_asset(f"{root}/MI_{name}"))
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(m, "Glow", 0.0)
    unreal.MaterialEditingLibrary.update_material_instance(m)
    EAL.save_loaded_asset(m)
    return m


def level(data):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    act = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        les.load_level(LEVEL)
        act.destroy_actors(act.get_all_level_actors())
    else:
        les.new_level(LEVEL)

    def put(name, at, turn=0.0, scale=1.0, where="City"):
        mesh = EAL.load_asset(f"{MESH}/{name}")
        a = act.spawn_actor_from_object(mesh, pos(at), yaw(turn))
        a.set_actor_label(name)
        a.set_folder_path(where)
        if scale != 1:
            a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        c = a.static_mesh_component
        c.set_collision_profile_name("NoCollision")
        if name.endswith("_glass"):
            c.set_editor_property("cast_shadow", False)
        return a, c
    names = {m["mesh"] for m in data["meshes"]}
    for m in data["meshes"]:
        if m["kind"] in ("city", "street") or m["mesh"].startswith(("subway", "koban")):
            put(m["mesh"], m["pivot"], where="City" if m["kind"] == "city" else "Street")
        elif m["kind"] == "collision":
            a, c = put(m["mesh"], (0, 0, 0), where="Collision")
            c.set_collision_profile_name("BlockAll")
            c.set_editor_property("visible", False)
            c.set_editor_property("cast_shadow", False)
    groups = {}
    for i in data["instances"]:
        for n in (i["prop"], i["prop"] + "_glass"):
            if n in names:
                groups.setdefault(n, []).append(i)
    for n, g in groups.items():
        if len(g) >= CROWD:
            many(act, n, g)
            continue
        for i in g:
            _, c = put(n, i["pos"], i["yaw"], i["scale"], "Props")
            if n.endswith("_body"):                                      # a parked vehicle: its lamps are off
                for k in ("head_lamp", "tail_lamp"):
                    c.set_material_by_name(k, unlit(k))

    def light(cls, l, k):
        d = l.get("dir", [0, 0, -1])
        rot = unreal.MathLibrary.make_rot_from_x(unreal.Vector(d[0], -d[1], d[2]))
        a = act.spawn_actor_from_class(cls, pos(l["pos"]), rot)
        a.set_actor_label(f"Light_{l['kind']}_{k:03d}")
        a.set_folder_path("Lights")
        a.set_editor_property("tags", ["NightLight"])
        c = a.get_component_by_class(unreal.LocalLightComponent)
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        c.set_editor_property("intensity", l["lumens"])
        c.set_editor_property("light_color", unreal.LinearColor(l["color"][0], l["color"][1], l["color"][2], 1).to_color(True))
        c.set_editor_property("attenuation_radius", l["reach"] * 100)
        return c
    for k, l in enumerate(data["lights"]):
        if l["kind"] == "rect":
            c = light(unreal.RectLight, l, k)
            c.set_editor_property("source_width", l["size"][0] * 100)
            c.set_editor_property("source_height", l["size"][1] * 100)
        elif l["kind"] == "spot":
            c = light(unreal.SpotLight, l, k)
            c.set_editor_property("outer_cone_angle", l["angle"])
            c.set_editor_property("inner_cone_angle", l["angle"] * .4)
            c.set_editor_property("source_radius", l["radius"] * 100)
        else:
            c = light(unreal.PointLight, l, k)
            c.set_editor_property("source_radius", l["radius"] * 100)

    # sky, sun, fog, exposure; the game's ACityDirector drives them by the clock
    def env(cls, label, at=(0, 0, 0)):
        a = act.spawn_actor_from_class(cls, pos(at), unreal.Rotator())
        a.set_actor_label(label)
        a.set_folder_path("Sky")
        return a
    sun = env(unreal.DirectionalLight, "Sun", (0, 0, 60))
    c = sun.get_component_by_class(unreal.DirectionalLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity", 75000)
    c.set_editor_property("light_source_angle", .53)
    c.set_editor_property("atmosphere_sun_light", True)
    c.set_editor_property("dynamic_shadow_distance_movable_light", 60000)
    sun.set_actor_rotation(sun_rotation(data, 14.0), False)
    env(unreal.SkyAtmosphere, "SkyAtmosphere")
    env(unreal.VolumetricCloud, "Clouds")
    s = env(unreal.SkyLight, "SkyLight", (0, 0, 30)).get_component_by_class(unreal.SkyLightComponent)
    s.set_mobility(unreal.ComponentMobility.MOVABLE)
    s.set_editor_property("real_time_capture", True)
    f = env(unreal.ExponentialHeightFog, "Fog").get_component_by_class(unreal.ExponentialHeightFogComponent)
    f.set_editor_property("fog_density", .006)
    f.set_editor_property("fog_height_falloff", .05)
    f.set_editor_property("enable_volumetric_fog", True)
    v = env(unreal.PostProcessVolume, "Look")
    v.set_editor_property("unbound", True)
    p = v.get_editor_property("settings")
    for k, x in dict(auto_exposure_min_brightness=9.0, auto_exposure_max_brightness=14.5, auto_exposure_bias=.6, bloom_intensity=.45, vignette_intensity=.25, film_grain_intensity=.05, motion_blur_amount=.25,
                     lumen_scene_lighting_quality=1.0, lumen_final_gather_quality=2.0, lumen_reflection_quality=2.0, lumen_max_trace_distance=30000.0, mega_lights=True).items():
        if not hasattr(p, k):
            unreal.log_warning(f"[ginza] post process setting {k} is not in this engine version")
            continue
        p.set_editor_property("override_" + k if not isinstance(x, bool) else "override_b_" + k, True)
        p.set_editor_property(k, x)
    v.set_editor_property("settings", p)
    me = next(c for c in data["parked"] if c.get("player"))
    act.spawn_actor_from_class(unreal.PlayerStart, pos((me["x"], me["y"], 1.2)), yaw(me["yaw"])).set_folder_path("Game")
    les.save_current_level()


def sun_rotation(data, hour):
    """Early November in Tokyo; same formula as ACityDirector::SunRotation."""
    lat, dec, h = math.radians(data["latitude"]), math.radians(-14.5), math.radians((hour - 11.4) * 15)
    alt = math.asin(math.sin(lat) * math.sin(dec) + math.cos(lat) * math.cos(dec) * math.cos(h))
    az = math.atan2(math.sin(h), math.cos(h) * math.sin(lat) - math.tan(dec) * math.cos(lat)) + math.pi
    a = math.radians(data["north"]) - az
    return unreal.MathLibrary.make_rot_from_x(unreal.Vector(-math.cos(alt) * math.cos(a), math.cos(alt) * math.sin(a), -math.sin(alt)))


def main():
    global NAME, MESH, TEMP, LEVEL
    out, t = folder(), time.time()
    data = json.load(open(os.path.join(out, "level.json"), encoding="utf-8"))
    NAME = data.get("level", "Ginza")
    MESH, TEMP, LEVEL = f"/Game/{NAME}/Meshes", f"/Game/{NAME}/_in", f"/Game/{NAME}/{NAME}"
    dest = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Data")
    os.makedirs(dest, exist_ok=True)
    shutil.copyfile(os.path.join(out, "level.json"), os.path.join(dest, "level.json" if NAME == "Ginza" else f"level_{NAME.lower()}.json"))      # ACityDirector::Load looks for the same names
    mats = ginza_materials.build(out)
    log(len(mats), "materials,", f"{time.time() - t:.0f} s")
    meshes(out, data, mats)
    log(len(data["meshes"]) - 1, "meshes,", f"{time.time() - t:.0f} s")
    level(data)
    for d in {"Ginza", NAME}:                                            # the materials of every area are in /Game/Ginza
        EAL.save_directory(f"/Game/{d}", True, True)
    log("level saved,", f"{time.time() - t:.0f} s")


if __name__ == "__main__":
    try:
        main()
    finally:
        if "-unattended" in unreal.SystemLibrary.get_command_line():
            unreal.SystemLibrary.quit_editor()
