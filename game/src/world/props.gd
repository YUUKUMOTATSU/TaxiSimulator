class_name Props
extends RefCounted
## Street furniture meshes, built once. Instance types match tools/mapgen/tiles.py.

enum {LAMP, POLE, GINKGO, ZELKOVA, VENDING, POSTBOX, BUSSTOP, GUARD, STOPSIGN, SPEEDSIGN,
	TXT_STOP, TXT_SPEED, ARROW, HEDGE, ROOFUNIT, TANK, MANHOLE, STAND, BOLLARD, CONE}

const STEEL := Color(0.36, 0.37, 0.38)
const WHITE := Color(0.72, 0.72, 0.70)
const DARK := Color(0.05, 0.05, 0.055)
const CONCRETE := Color(0.42, 0.41, 0.39)

static var mesh := {}
static var sig_pole: ArrayMesh
static var sig_arm: ArrayMesh
static var sig_head: ArrayMesh
static var sig_arrow: ArrayMesh
static var sig_ped: ArrayMesh
static var light_pool: ArrayMesh
static var beacon: ArrayMesh


static func setup() -> void:
	if not mesh.is_empty():
		return
	Mats.setup()
	mesh[LAMP] = _lamp()
	mesh[POLE] = _pole()
	mesh[GINKGO] = _tree(true)
	mesh[ZELKOVA] = _tree(false)
	mesh[VENDING] = _vending()
	mesh[POSTBOX] = _postbox()
	mesh[BUSSTOP] = _busstop()
	mesh[GUARD] = _guard()
	mesh[STOPSIGN] = _sign_post(Rect2(0, 0, 0.125, 0.5), 2.3, 0.8)
	mesh[SPEEDSIGN] = _sign_post(Rect2(0.125, 0, 0.125, 0.5), 2.6, 0.6)
	mesh[STAND] = _sign_post(Rect2(0.125, 0.5, 0.125, 0.5), 2.4, 0.7)
	mesh[TXT_STOP] = _flat(3.8, 1.35)
	mesh[TXT_SPEED] = _flat(5.0, 1.9)
	mesh[ARROW] = _flat(5.0, 1.75)
	mesh[HEDGE] = _hedge()
	mesh[MANHOLE] = _manhole()
	mesh[ROOFUNIT] = _roof_unit()
	mesh[TANK] = _tank()
	mesh[CONE] = _cone()
	_signals()
	light_pool = ArrayMesh.new()
	var k := MeshKit.new()
	k.quad(Vector3(-11, 0, -11), Vector3(11, 0, -11), Vector3(11, 0, 11), Vector3(-11, 0, 11), Color.WHITE)
	k.commit(Mats.shader("light_pool"), light_pool)


## Speed limit plates share a mesh layout; one mesh per number.
static func speed_sign(v: int) -> ArrayMesh:
	var key := "speed%d" % v
	if not mesh.has(key):
		mesh[key] = _sign_post(Rect2(0.125 * clampi(v / 10 - 1, 1, 7), 0, 0.125, 0.5), 2.6, 0.6)
	return mesh[key]


static func _lamp() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.45, 0.6)
	var c := Color(0.30, 0.31, 0.32)
	k.tube(Vector3.ZERO, Vector3(0, 0.9, 0), 0.10, 0.09, c, 10)
	k.tube(Vector3(0, 0.9, 0), Vector3(0, 7.6, 0), 0.075, 0.05, c, 10)
	k.tube(Vector3(0, 7.55, 0), Vector3(0.7, 8.25, 0), 0.045, 0.04, c, 8)
	k.tube(Vector3(0.7, 8.25, 0), Vector3(2.0, 8.4, 0), 0.04, 0.035, c, 8)
	var b := Basis(Vector3.BACK, 0.10)
	k.box(Vector3(2.35, 8.42, 0), Vector3(0.42, 0.045, 0.15), c, b)
	k.quad(Vector3(1.98, 8.345, 0.13), Vector3(2.72, 8.415, 0.13), Vector3(2.72, 8.415, -0.13), Vector3(1.98, 8.345, -0.13), Color(1.0, 0.86, 0.66, 0.0))
	return k.commit(Mats.prop)


static func _pole() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.9, 0.0)
	k.tube(Vector3.ZERO, Vector3(0, 11.6, 0), 0.17, 0.105, CONCRETE, 12, true)
	# yellow and black guard sleeve
	for i in 6:
		k.tube(Vector3(0, 0.5 + i * 0.25, 0), Vector3(0, 0.75 + i * 0.25, 0), 0.178, 0.176, Color(0.55, 0.40, 0.02) if i % 2 == 0 else Color(0.03, 0.03, 0.03), 12)
	k.surf = Vector2(0.5, 0.5)
	for y: float in [11.0, 10.0]:
		k.box(Vector3(0, y, 0), Vector3(0.95, 0.045, 0.045), STEEL)
		for x: float in [-0.85, 0.0, 0.85]:
			k.tube(Vector3(x, y + 0.04, 0), Vector3(x, y + 0.24, 0), 0.045, 0.03, Color(0.75, 0.75, 0.73), 6, true)
	# pole transformer
	k.tube(Vector3(0.36, 7.9, 0), Vector3(0.36, 8.9, 0), 0.26, 0.26, Color(0.50, 0.51, 0.50), 14, true)
	k.box(Vector3(0.12, 8.2, 0), Vector3(0.16, 0.04, 0.05), STEEL)
	k.box(Vector3(0.12, 8.7, 0), Vector3(0.16, 0.04, 0.05), STEEL)
	k.tube(Vector3(0.36, 8.9, 0.12), Vector3(0.36, 9.1, 0.12), 0.04, 0.03, Color(0.3, 0.2, 0.15), 6, true)
	k.tube(Vector3(0.36, 8.9, -0.12), Vector3(0.36, 9.1, -0.12), 0.04, 0.03, Color(0.3, 0.2, 0.15), 6, true)
	# telecom closure and lamp
	k.tube(Vector3(-0.05, 6.35, -0.55), Vector3(-0.05, 6.35, 0.55), 0.075, 0.075, DARK, 8, true)
	k.tube(Vector3(0.1, 5.3, 0), Vector3(0.75, 5.55, 0), 0.02, 0.02, STEEL, 6)
	k.box(Vector3(0.9, 5.54, 0), Vector3(0.2, 0.035, 0.07), Color(0.6, 0.6, 0.6))
	k.quad(Vector3(0.72, 5.5, 0.06), Vector3(1.08, 5.5, 0.06), Vector3(1.08, 5.5, -0.06), Vector3(0.72, 5.5, -0.06), Color(0.92, 0.96, 1.0, 0.2))
	for i in 9:
		k.tube(Vector3(0, 2.6 + i * 0.45, 0), Vector3(0, 2.6 + i * 0.45, 0.30 if i % 2 else -0.30), 0.01, 0.01, STEEL, 4)
	# address plate and advert
	k.box(Vector3(0.0, 2.4, 0.19), Vector3(0.12, 0.42, 0.006), Color(0.05, 0.18, 0.42))
	k.box(Vector3(0.0, 2.4, -0.19), Vector3(0.12, 0.42, 0.006), Color(0.05, 0.18, 0.42))
	return k.commit(Mats.prop)


static func _tree(ginkgo: bool) -> ArrayMesh:
	var rng := RandomNumberGenerator.new()
	rng.seed = 5 if ginkgo else 9
	var t := MeshKit.new()
	t.surf = Vector2(0.95, 0.0)
	var bark := Color(0.15, 0.125, 0.10) if ginkgo else Color(0.22, 0.19, 0.16)
	var top := 8.6 if ginkgo else 6.4
	t.tube(Vector3.ZERO, Vector3(0.04, 2.6, 0.03), 0.19, 0.14, bark, 9)
	t.tube(Vector3(0.04, 2.6, 0.03), Vector3(0, top, 0), 0.14, 0.03, bark, 8)
	for i in 9:
		var a := i * 2.4
		var y := 2.5 + i * (0.6 if ginkgo else 0.28)
		var r := (2.0 - i * 0.16) if ginkgo else (2.5 + 0.4 * sin(i * 1.7))
		t.tube(Vector3(0, y, 0), Vector3(cos(a) * r, y + (0.8 if ginkgo else 2.4), sin(a) * r), 0.06, 0.018, bark, 5)
	var m := t.commit(Mats.prop)
	var l := MeshKit.new()
	var n := 110 if ginkgo else 130
	for i in n:
		var u := Vector3(rng.randfn(), rng.randfn(), rng.randfn()).normalized()
		var f := pow(rng.randf(), 0.4)
		var c: Vector3
		if ginkgo:   # narrow cone
			var y := rng.randf_range(2.4, 9.4)
			var rad := 2.15 * pow(1.0 - (y - 2.2) / 7.8, 0.8)
			c = Vector3(u.x, 0, u.z).normalized() * rad * f
			c.y = y
			u = (Vector3(u.x, 0, u.z).normalized() + Vector3.UP * 0.35).normalized()
		else:        # rounded vase
			c = Vector3(u.x * 3.5, u.y * 2.6, u.z * 3.5) * f + Vector3(0, 6.6, 0)
		var s := rng.randf_range(0.62, 0.95)
		var side := Vector3(rng.randfn(), rng.randfn() * 0.5, rng.randfn()).normalized()
		var upv := side.cross(Vector3(rng.randfn(), rng.randfn(), rng.randfn())).normalized()
		var o := l.v.size()
		l.v.append_array([c - side * s + upv * s, c + side * s + upv * s, c + side * s - upv * s, c - side * s - upv * s])
		for q in 4:
			l.n.append((u + (l.v[o + q] - c).normalized() * 0.35).normalized())
			var h := clampf((l.v[o + q].y - 2.5) / 6.5, 0.0, 1.0) * 0.55 + 0.45 * f
			l.col.append(Color(h, h, h))
			l.uv2.append(Vector2.ZERO)
		l.uv.append_array([Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1)])
		l.idx.append_array([o, o + 1, o + 2, o, o + 2, o + 3])
	return l.commit(Mats.ginkgo_leaf if ginkgo else Mats.tree_leaf, m)


static func _vending() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.4, 0.2)
	k.box(Vector3(-0.02, 0.92, 0), Vector3(0.35, 0.91, 0.50), Color(0.62, 0.63, 0.63))
	var m := k.commit(Mats.prop)
	var f := MeshKit.new()
	f.quad(Vector3(0.335, 1.83, 0.5), Vector3(0.335, 1.83, -0.5), Vector3(0.335, 0.03, -0.5), Vector3(0.335, 0.03, 0.5), Color.WHITE, Rect2(0, 0, 0.25, 1))
	return f.commit(Mats.vending, m)


static func _postbox() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.35, 0.0)
	k.box(Vector3(0, 0.3, 0), Vector3(0.09, 0.3, 0.09), Color(0.25, 0.25, 0.25))
	k.box(Vector3(0, 0.98, 0), Vector3(0.24, 0.42, 0.30), Color(0.62, 0.03, 0.02))
	k.box(Vector3(0.245, 1.18, 0), Vector3(0.006, 0.03, 0.22), DARK)
	k.box(Vector3(0.245, 0.88, 0), Vector3(0.004, 0.12, 0.13), Color(0.85, 0.85, 0.82))
	return k.commit(Mats.prop)


static func _busstop() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.5, 0.2)
	k.tube(Vector3.ZERO, Vector3(0, 2.4, 0), 0.03, 0.03, STEEL, 8)
	k.tube(Vector3.ZERO, Vector3(0, 0.12, 0), 0.26, 0.22, CONCRETE, 12, true)
	k.box(Vector3(0, 1.35, 0), Vector3(0.02, 0.42, 0.26), Color(0.85, 0.86, 0.85))
	return _add_sign(k.commit(Mats.prop), Rect2(0, 0.5, 0.125, 0.5), 2.35, 0.56, true)


static func _add_sign(m: ArrayMesh, r: Rect2, y: float, s: float, both := false) -> ArrayMesh:
	var f := MeshKit.new()
	var h := s * 0.5
	f.quad(Vector3(-0.045, y + h, -h), Vector3(-0.045, y + h, h), Vector3(-0.045, y - h, h), Vector3(-0.045, y - h, -h), Color.WHITE, r)
	if both:
		f.quad(Vector3(0.045, y + h, h), Vector3(0.045, y + h, -h), Vector3(0.045, y - h, -h), Vector3(0.045, y - h, h), Color.WHITE, r)
	return f.commit(Mats.signs, m)


static func _sign_post(r: Rect2, y: float, s: float) -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.45, 0.5)
	k.tube(Vector3.ZERO, Vector3(0, y + s * 0.5, 0), 0.032, 0.032, Color(0.62, 0.62, 0.61), 8, true)
	return _add_sign(k.commit(Mats.prop), r, y, s)


static func _guard() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.4, 0.1)
	k.tube(Vector3(0, 0, 0), Vector3(0, 0.86, 0), 0.035, 0.035, WHITE, 8, true)
	for y: float in [0.80, 0.55, 0.32]:
		k.tube(Vector3(-1.5, y, 0), Vector3(1.5, y, 0), 0.024, 0.024, WHITE, 6)
	return k.commit(Mats.prop)


static func _flat(l: float, w: float) -> ArrayMesh:
	var k := MeshKit.new()
	k.quad(Vector3(l / 2, 0.022, -w / 2), Vector3(l / 2, 0.022, w / 2), Vector3(-l / 2, 0.022, w / 2), Vector3(-l / 2, 0.022, -w / 2), Color.WHITE)
	return k.commit(Mats.road_text)


static func _hedge() -> ArrayMesh:
	var rng := RandomNumberGenerator.new()
	rng.seed = 3
	var k := MeshKit.new()
	k.surf = Vector2(0.95, 0)
	k.box(Vector3(0, 0.08, 0), Vector3(1.0, 0.1, 0.5), Color(0.36, 0.355, 0.34))
	k.box(Vector3(0, 0.45, 0), Vector3(1.0, 0.30, 0.36), Color(0.025, 0.045, 0.012))
	var m := k.commit(Mats.prop)
	var l := MeshKit.new()
	for i in 22:
		var c := Vector3(rng.randf_range(-1, 1), rng.randf_range(0.35, 0.82), rng.randf_range(-0.4, 0.4))
		var u := Vector3(rng.randfn(), 0.6, rng.randfn()).normalized()
		var a := u.cross(Vector3(rng.randfn(), rng.randfn(), rng.randfn())).normalized() * 0.30
		var b := u.cross(a).normalized() * 0.30
		var o := l.v.size()
		l.v.append_array([c - a + b, c + a + b, c + a - b, c - a - b])
		for q in 4:
			l.n.append(u)
			l.col.append(Color.WHITE * (c.y))
			l.uv2.append(Vector2.ZERO)
		l.uv.append_array([Vector2(0.1, 0.1), Vector2(0.6, 0.1), Vector2(0.6, 0.6), Vector2(0.1, 0.6)])
		l.idx.append_array([o, o + 1, o + 2, o, o + 2, o + 3])
	return l.commit(Mats.tree_leaf, m)


static func _manhole() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.5, 0.7)
	var c := Color(0.10, 0.095, 0.09)
	for i in 20:
		var a := TAU * i / 20
		var b := TAU * (i + 1) / 20
		k.tri(Vector3(0, 0.02, 0), Vector3(cos(b), 0, sin(b)) * 0.31 + Vector3(0, 0.02, 0), Vector3(cos(a), 0, sin(a)) * 0.31 + Vector3(0, 0.02, 0), Vector3.UP, c * (1.25 if i % 2 else 0.8))
	return k.commit(Mats.prop)


static func _roof_unit() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.55, 0.2)
	k.box(Vector3(0, 0.75, 0), Vector3(0.5, 0.65, 0.4), Color(0.58, 0.58, 0.56))
	k.tube(Vector3(0, 1.4, 0), Vector3(0, 1.5, 0), 0.32, 0.32, Color(0.14, 0.14, 0.14), 12, true)
	k.box(Vector3(0, 0.05, 0), Vector3(0.55, 0.05, 0.45), Color(0.3, 0.3, 0.3))
	return k.commit(Mats.prop)


static func _tank() -> ArrayMesh:
	var k := MeshKit.new()
	k.surf = Vector2(0.6, 0.0)
	for x: float in [-0.8, 0.8]:
		for z: float in [-0.8, 0.8]:
			k.tube(Vector3(x, 0, z), Vector3(x, 1.0, z), 0.05, 0.05, STEEL, 5)
	k.box(Vector3(0, 2.0, 0), Vector3(1.05, 1.0, 1.05), Color(0.66, 0.66, 0.60))
	return k.commit(Mats.prop)


static func _cone() -> ArrayMesh:
	var k := MeshKit.new()
	k.box(Vector3(0, 0.02, 0), Vector3(0.19, 0.02, 0.19), Color(0.7, 0.10, 0.02))
	k.tube(Vector3(0, 0.03, 0), Vector3(0, 0.7, 0), 0.14, 0.03, Color(0.8, 0.12, 0.02), 12, true)
	k.tube(Vector3(0, 0.33, 0), Vector3(0, 0.48, 0), 0.095, 0.070, Color(0.85, 0.85, 0.85), 12)
	return k.commit(Mats.prop)


# lamp ids are stored in vertex alpha, see signal.gdshader
static func _lamp_disc(k: MeshKit, c: Vector3, s: float, color: Color, id: int, face := -1.0) -> void:
	color.a = 1.0 - id * 0.1
	k.quad(c + Vector3(0, s, face * s), c + Vector3(0, s, -face * s), c + Vector3(0, -s, -face * s), c + Vector3(0, -s, face * s), color)


static func _signals() -> void:
	var g := Color(0.42, 0.43, 0.43)
	var k := MeshKit.new()
	k.surf = Vector2(0.5, 0.4)
	k.tube(Vector3.ZERO, Vector3(0, 6.5, 0), 0.11, 0.085, g, 12, true)
	k.box(Vector3(-0.17, 2.0, 0), Vector3(0.10, 0.30, 0.17), Color(0.5, 0.51, 0.5))
	sig_pole = k.commit(Mats.prop)
	k = MeshKit.new()          # unit length along +z
	k.surf = Vector2(0.5, 0.4)
	k.tube(Vector3(0, 5.75, 0), Vector3(0, 5.95, 1), 0.05, 0.035, g, 8)
	k.tube(Vector3(0, 6.35, 0), Vector3(0, 6.0, 1), 0.03, 0.025, g, 6)
	sig_arm = k.commit(Mats.prop)
	k = MeshKit.new()          # faces -x; green on the driver's left
	var body := Color(0.33, 0.34, 0.34, 1.0)
	k.box(Vector3(0.0, 5.62, 0), Vector3(0.065, 0.20, 0.60), body)
	for i in 3:
		var z := (i - 1) * 0.375
		_lamp_disc(k, Vector3(-0.07, 5.62, z), 0.155, [Color(0.02, 0.95, 0.62), Color(1.0, 0.62, 0.02), Color(1.0, 0.045, 0.02)][i], i + 1)
		# visor
		for s in 7:
			var a0 := lerpf(-0.35, PI + 0.35, s / 7.0)
			var a1 := lerpf(-0.35, PI + 0.35, (s + 1) / 7.0)
			var p0 := Vector3(-0.07, 5.62 + sin(a0) * 0.17, z - cos(a0) * 0.17)
			var p1 := Vector3(-0.07, 5.62 + sin(a1) * 0.17, z - cos(a1) * 0.17)
			var o := Vector3(-0.17 * (0.45 + 0.55 * sin((a0 + a1) * 0.5)), -0.02, 0)
			k.quad(p0, p1, p1 + o, p0 + o, body)
	sig_head = k.commit(Mats.signal_)
	k = MeshKit.new()
	k.box(Vector3(0.0, 5.23, 0.375), Vector3(0.06, 0.18, 0.19), body)
	_lamp_disc(k, Vector3(-0.065, 5.23, 0.375), 0.15, Color(0.02, 0.95, 0.62), 4)
	sig_arrow = k.commit(Mats.signal_)
	k = MeshKit.new()          # pedestrian head faces +x
	k.tube(Vector3.ZERO, Vector3(0, 2.95, 0), 0.05, 0.05, g, 8, true)
	k.box(Vector3(0.12, 2.6, 0), Vector3(0.07, 0.33, 0.17), body)
	k.quad(Vector3(0.195, 2.91, 0.15), Vector3(0.195, 2.91, -0.15), Vector3(0.195, 2.62, -0.15), Vector3(0.195, 2.62, 0.15), Color(1.0, 0.05, 0.03, 0.4))
	k.quad(Vector3(0.195, 2.59, 0.15), Vector3(0.195, 2.59, -0.15), Vector3(0.195, 2.30, -0.15), Vector3(0.195, 2.30, 0.15), Color(0.02, 0.95, 0.6, 0.5))
	k.box(Vector3(0.05, 1.1, 0.06), Vector3(0.05, 0.10, 0.06), Color(0.75, 0.6, 0.05, 1.0))
	sig_ped = k.commit(Mats.signal_)
