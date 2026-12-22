class_name CarModel
extends Node3D
## Visual side of a vehicle: body, glass, cabin, wheels, lamps and taxi equipment.
## Geometry comes from tools/vehicles; materials are assigned here by surface name.

const DIR := "res://assets/vehicles/"

## Paint schemes. The companies are fictional.
const LIVERIES := {
	"indigo": {"paint": Color(0.018, 0.022, 0.085), "flake": 0.5},
	"black": {"paint": Color(0.008, 0.008, 0.010), "flake": 0.5},
	"yellow_red": {"paint": Color(0.93, 0.56, 0.02), "stripe": Color(0.68, 0.03, 0.03), "stripe_z": 0.68, "flake": 0.0},
	"green": {"paint": Color(0.03, 0.30, 0.11), "stripe": Color(0.93, 0.93, 0.90), "stripe_z": 0.68, "flake": 0.0},
	"white_blue": {"paint": Color(0.86, 0.87, 0.88), "paint2": Color(0.04, 0.17, 0.52), "split": 0.70, "flake": 0.0},
	"orange_white": {"paint": Color(0.92, 0.91, 0.87), "paint2": Color(0.86, 0.22, 0.02), "split": 0.72, "flake": 0.0},
	"pearl": {"paint": Color(0.80, 0.80, 0.78), "flake": 0.35},
	"silver": {"paint": Color(0.42, 0.44, 0.46), "flake": 0.9},
}

static var _specs := {}
static var _mats := {}
static var _packed := {}

var model := ""
var spec := {}
var wheels: Array[Node3D] = []
var steering: Node3D
var door: Node3D
var door_liner: Node3D
var body_parts: Array[MeshInstance3D] = []
var screens := {}
var sign_mesh: MeshInstance3D
var andon_mesh: MeshInstance3D
var _door_base := Vector3.ZERO


static func specs() -> Dictionary:
	if _specs.is_empty():
		_specs = JSON.parse_string(FileAccess.get_file_as_string(DIR + "specs.json"))
	return _specs


static func _std(color: Color, rough: float, metal := 0.0, extra := {}) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = rough
	m.metallic = metal
	for k in extra:
		m.set(k, extra[k])
	return m


static func part_material(part: String) -> Material:
	if _mats.has(part):
		return _mats[part]
	var m: Material
	match part:
		"dash": m = _std(Color(0.028, 0.029, 0.032), 0.78)
		"piano": m = _std(Color(0.012, 0.012, 0.014), 0.16)
		"metal": m = _std(Color(0.55, 0.56, 0.58), 0.35, 0.9)
		"fabric_light": m = _std(Color(0.62, 0.60, 0.56), 0.9)
		"seat": m = _std(Color(0.045, 0.047, 0.055), 0.82)
		"cover": m = _std(Color(0.86, 0.86, 0.84), 0.92)
		"leather": m = _std(Color(0.02, 0.02, 0.022), 0.55)
		"tyre": m = _std(Color(0.018, 0.018, 0.019), 0.88)
		"rim": m = _std(Color(0.62, 0.63, 0.66), 0.32, 0.75)
		"wheel_dark", "frame": m = _std(Color(0.012, 0.012, 0.013), 0.9)
		"disc": m = _std(Color(0.35, 0.34, 0.33), 0.45, 0.9)
		"chrome": m = _std(Color(0.88, 0.89, 0.91), 0.08, 1.0)
		"black_gloss": m = _std(Color(0.012, 0.012, 0.013), 0.22)
		"panel": m = _std(Color(0.80, 0.81, 0.82), 0.42)
		"lamp_red": m = _std(Color(0.45, 0.01, 0.01), 0.2, 0.0, {"emission_enabled": true, "emission": Color(1, 0.05, 0.02), "emission_energy_multiplier": 0.5})
		"mirror_l", "mirror_r": m = _std(Color(0.80, 0.84, 0.86), 0.03, 1.0)
		"acrylic": m = _std(Color(0.9, 0.95, 0.97, 0.10), 0.05, 0.0, {"transparency": BaseMaterial3D.TRANSPARENCY_ALPHA})
		"plate": m = _atlas("plates.png", Vector2(4, 8), 0.06, 0.4)
		"supersign": m = _atlas("supersign.png", Vector2(1, 8), 2.4, 0.3)
		"andon":
			var s := ShaderMaterial.new()
			s.shader = load("res://shaders/andon.gdshader")
			s.set_shader_parameter("atlas", load("res://assets/textures/andon.png"))
			m = s
		_: m = _std(Color(0.05, 0.05, 0.05), 0.4)
	_mats[part] = m
	return m


static func _atlas(tex: String, cells: Vector2, glow: float, rough: float) -> ShaderMaterial:
	var s := ShaderMaterial.new()
	s.shader = load("res://shaders/atlas_quad.gdshader")
	s.set_shader_parameter("atlas", load("res://assets/textures/" + tex))
	s.set_shader_parameter("cells", cells)
	s.set_shader_parameter("glow", glow)
	s.set_shader_parameter("rough", rough)
	return s


static func body_material(id: String, livery: String, mode: int, opaque: bool, kind := "body") -> ShaderMaterial:
	var key := "%s|%s|%d|%s|%s" % [id, livery, mode, opaque, kind]
	if _mats.has(key):
		return _mats[key]
	var m := ShaderMaterial.new()
	m.shader = load("res://shaders/car_%s.gdshader" % kind)
	m.set_shader_parameter("art_a", load(DIR + id + "_a.png"))
	m.set_shader_parameter("door_mode", mode)
	if kind == "body":
		var l: Dictionary = LIVERIES.get(livery, LIVERIES.pearl)
		m.set_shader_parameter("art_b", load(DIR + id + "_b.png"))
		m.set_shader_parameter("paint", l.paint)
		m.set_shader_parameter("paint2", l.get("paint2", l.paint))
		m.set_shader_parameter("split_z", l.get("split", 9.0))
		m.set_shader_parameter("stripe", l.get("stripe", Color.WHITE))
		m.set_shader_parameter("stripe_z", l.get("stripe_z", -9.0))
		m.set_shader_parameter("flake", l.flake)
		m.set_shader_parameter("opaque_glass", opaque)
		if not opaque:
			m.next_pass = body_material(id, livery, mode, false, "glass")
	_mats[key] = m
	return m


static func paint_material(livery: String) -> StandardMaterial3D:
	var key := "paint|" + livery
	if not _mats.has(key):
		var c: Color = LIVERIES.get(livery, LIVERIES.pearl).paint
		_mats[key] = _std(c, 0.28, 0.1, {"clearcoat_enabled": true, "clearcoat": 0.9, "clearcoat_roughness": 0.05})
	return _mats[key]


## detail: true for the car the player can sit in, false for street traffic.
func build(id: String, livery := "indigo", detail := true, plate := 0, company := 0) -> CarModel:
	model = id
	spec = specs()[id]
	if not _packed.has(id):
		_packed[id] = load(DIR + id + ".glb")
	var src: Node3D = _packed[id].instantiate()
	var has_cabin := src.has_node("liner")
	for n: Node in src.get_children():
		var mi := n as MeshInstance3D
		if mi == null:
			continue
		var nm := String(mi.name)
		if nm == "wheel":
			_make_wheels(mi)
			continue
		if not detail and nm in ["door", "door_liner", "liner", "interior", "steering"]:
			continue
		if nm == "body_far" and detail or nm == "body" and not detail and has_cabin:
			continue
		var copy := MeshInstance3D.new()
		copy.name = nm
		copy.mesh = mi.mesh
		copy.position = mi.position
		add_child(copy)
		for i in copy.mesh.get_surface_count():
			var part: String = mi.mesh.surface_get_material(i).resource_name
			var m: Material
			match part:
				"body": m = body_material(id, livery, 1 if detail and has_cabin else 0, not (detail and has_cabin))
				"door": m = body_material(id, livery, 2, false)
				"liner": m = body_material(id, livery, 1, false, "liner")
				"door_liner": m = body_material(id, livery, 2, false, "liner")
				"paint": m = paint_material(livery)
				_: m = part_material(part)
			copy.set_surface_override_material(i, m)
			if part in ["cluster", "nav", "meter", "card", "rear_ad", "mirror_l", "mirror_r"]:
				screens[part] = [copy, i]
			if part == "supersign":
				sign_mesh = copy
		match nm:
			"body", "body_far", "door": body_parts.append(copy)
			"steering": steering = copy
			"andon":
				andon_mesh = copy
				copy.set_instance_shader_parameter("cell", float(company))
			"extras": copy.set_instance_shader_parameter("cell", float(plate))
		if nm == "door":
			door = copy
			_door_base = copy.position
		elif nm == "door_liner":
			door_liner = copy
	src.free()
	return self


func _make_wheels(src: MeshInstance3D) -> void:
	for i in 4:
		var hub := Node3D.new()
		var side := -1.0 if i % 2 == 0 else 1.0   # 0 FL, 1 FR, 2 RL, 3 RR
		hub.position = Vector3(side * spec.track * 0.5, spec.tyre, (-0.5 if i < 2 else 0.5) * spec.wheelbase)
		var spin := Node3D.new()
		hub.add_child(spin)
		var mi := MeshInstance3D.new()
		mi.mesh = src.mesh
		for s in mi.mesh.get_surface_count():
			mi.set_surface_override_material(s, part_material(src.mesh.surface_get_material(s).resource_name))
		if side > 0.0:
			mi.rotation.y = PI
		spin.add_child(mi)
		add_child(hub)
		wheels.append(hub)


func set_screen(part: String, mat: Material) -> void:
	if screens.has(part):
		screens[part][0].set_surface_override_material(screens[part][1], mat)


## x head (0/1/2), y tail 0..1, z/w left and right blinker.
func set_lights(v: Vector4) -> void:
	for b in body_parts:
		b.set_instance_shader_parameter("lights", v)


func set_tint(c: Color) -> void:
	for b in body_parts:
		b.set_instance_shader_parameter("tint", Vector3(c.r, c.g, c.b))


func set_dirt(v: float) -> void:
	for b in body_parts:
		b.set_instance_shader_parameter("dirt", v)


## Index into the LED sign atlas: 0 空車 1 賃走 2 迎車 3 回送 4 支払 5 割増 6 予約
func set_sign(state: int) -> void:
	if sign_mesh:
		sign_mesh.set_instance_shader_parameter("cell", float(state))


func set_andon(lit: bool) -> void:
	if andon_mesh:
		andon_mesh.set_instance_shader_parameter("lit", 1.0 if lit else 0.02)


## Automatic rear left door, 0 closed .. 1 open.
func set_door(t: float) -> void:
	if door == null:
		return
	var x := Transform3D.IDENTITY
	if spec.door == "slide":
		var out := smoothstep(0.0, 0.25, t) * 0.10
		x.origin = Vector3(-out, 0, smoothstep(0.12, 1.0, t) * 0.86)
	else:
		x.basis = Basis(Vector3.UP, -smoothstep(0.0, 1.0, t) * deg_to_rad(64))
	for d in [door, door_liner]:
		d.transform = Transform3D(x.basis, _door_base + x.origin)


func set_wheel(i: int, y: float, steer: float, spin: float) -> void:
	var w := wheels[i]
	w.position.y = y
	w.rotation.y = steer
	(w.get_child(0) as Node3D).rotation.x = -spin


func set_steering(angle: float) -> void:
	if steering:
		steering.basis = Basis(Vector3(0, sin(spec.steer_tilt), cos(spec.steer_tilt)).normalized(), angle)
