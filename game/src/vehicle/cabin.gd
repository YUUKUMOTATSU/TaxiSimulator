class_name Cabin
extends Node
## Live displays inside the taxi and the reflections in its mirrors.

var shift: Shift
var car: PlayerCar
var inside := false
var _vp := {}
var _draw := {}
var _mirrors: Array[SubViewport] = []
var _cams: Array[Camera3D] = []
var _turn := 0
var _t := 0.0
var _nav: NavMap
var _glow: OmniLight3D


func setup(s: Shift) -> void:
	shift = s
	car = s.car
	_panel("cluster", Vector2i(768, 294), _cluster)
	_panel("meter", Vector2i(624, 198), _meter)
	_panel("card", Vector2i(480, 324), _card)
	_panel("rear_ad", Vector2i(480, 300), _ad)
	var v := _view("nav", Vector2i(688, 400))
	_nav = NavMap.new()
	_nav.size = Vector2(688, 400)
	v.add_child(_nav)
	_nav.setup(s)
	var strip := Control.new()
	strip.size = v.size
	strip.draw.connect(_nav_strip.bind(strip))
	v.add_child(strip)
	_draw["nav"] = strip
	_mirror("room", Vector2i(512, 144))
	_mirror("mirror_l", Vector2i(256, 160))
	_mirror("mirror_r", Vector2i(256, 160))
	# faint glow of the instruments so the cabin is readable after dark
	_glow = OmniLight3D.new()
	_glow.omni_range = 1.9
	_glow.light_energy = 0.0
	_glow.light_color = Color(0.72, 0.82, 1.0)
	_glow.light_specular = 0.2
	_glow.position = Vector3(car.spec.eye[0] * 0.55, car.spec.eye[1] + 0.06, car.spec.eye[2] - 0.12)
	car.add_child(_glow)
	set_inside(inside)


func _view(n: String, sz: Vector2i) -> SubViewport:
	var v := SubViewport.new()
	v.size = sz
	v.disable_3d = true
	v.render_target_update_mode = SubViewport.UPDATE_DISABLED
	add_child(v)
	_vp[n] = v
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.01, 0.01, 0.012)
	m.roughness = 0.25
	m.emission_enabled = true
	m.emission_texture = v.get_texture()
	m.emission_energy_multiplier = 1.0
	m.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
	m.emission = Color.WHITE
	car.car.set_screen(n, m)
	v.set_meta("mat", m)
	return v


func _panel(n: String, sz: Vector2i, f: Callable) -> void:
	var v := _view(n, sz)
	var c := Control.new()
	c.size = sz
	c.draw.connect(f.bind(c))
	v.add_child(c)
	_draw[n] = c


func _mirror(n: String, sz: Vector2i) -> void:
	var v := SubViewport.new()
	v.size = sz
	v.positional_shadow_atlas_size = 0
	v.render_target_update_mode = SubViewport.UPDATE_DISABLED
	v.use_occlusion_culling = false
	add_child(v)
	var cam := Camera3D.new()
	cam.near = 0.05
	cam.far = 420.0
	cam.fov = 17.0 if n == "room" else (34.0 if car.spec.eye[2] < 0.0 or n == "mirror_r" else 30.0)
	cam.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	v.add_child(cam)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_texture = v.get_texture()
	m.uv1_scale = Vector3(-1, 1, 1)
	m.uv1_offset = Vector3(1, 0, 0)
	m.albedo_color = Color(0.92, 0.94, 0.96)
	if n == "room":
		var q := MeshInstance3D.new()
		var qm := QuadMesh.new()
		qm.size = Vector2(0.236, 0.062)
		q.mesh = qm
		q.material_override = m
		var r: Array = car.spec.room
		var e: Array = car.spec.eye
		q.position = Vector3(r[0], r[1], r[2] + 0.0155)
		q.rotation = Vector3(0, 0.28, 0)
		q.set_meta("eye", e)
		car.add_child(q)
	else:
		car.car.set_screen(n, m)
	cam.set_meta("name", n)
	_mirrors.append(v)
	_cams.append(cam)


func set_inside(on: bool) -> void:
	inside = on


func _process(dt: float) -> void:
	if shift == null or not shift.ready_to_drive:
		return
	_t -= dt
	var once := SubViewport.UPDATE_ONCE
	if _t <= 0.0:
		_t = 0.05 if inside else 0.25
		_glow.light_energy = 0.6 * shift.city.sky.night if inside else 0.0
		_glow.visible = _glow.light_energy > 0.01
		var dim := lerpf(1.5, 0.55, shift.city.sky.night)
		for n: String in _vp:
			(_vp[n].get_meta("mat") as StandardMaterial3D).emission_energy_multiplier = dim
		for n in ["cluster", "meter", "nav"]:
			_draw[n].queue_redraw()
			_vp[n].render_target_update_mode = once
		if Engine.get_frames_drawn() % 12 == 0 or not has_meta("still"):
			set_meta("still", true)
			for n in ["card", "rear_ad"]:
				_draw[n].queue_redraw()
				_vp[n].render_target_update_mode = once
	if not inside or not Settings.mirrors:
		return
	# one mirror per frame
	_turn = (_turn + 1) % 3
	var i := _turn
	var gt := car.get_global_transform_interpolated()
	var cam := _cams[i]
	var n: String = cam.get_meta("name")
	var p: Vector3
	var y := PI
	var x := -0.02
	if n == "room":
		p = Vector3(0.0, car.spec.room[1] - 0.02, car.spec.room[2] + 0.12)
		y = PI
		x = -0.05
	else:
		var a: Array = car.car.screens[n]
		var mi: MeshInstance3D = a[0]
		var k := -1.0 if n == "mirror_l" else 1.0
		p = Vector3(k * (car.spec.width * 0.5 + 0.12), 1.0, -car.spec.front + 0.9 if car.spec.get("mirror", "") == "fender" else car.spec.eye[2] - 0.4)
		y = PI + k * 0.13
		mi.visible = true
		x = -0.05
	cam.global_transform = gt * Transform3D(Basis.from_euler(Vector3(x, y, 0)), p)
	_mirrors[i].render_target_update_mode = once


# ------------------------------------------------------------------- drawings
func _cluster(c: Control) -> void:
	var f := Style.font(true)
	var w := c.size.x
	c.draw_rect(Rect2(Vector2.ZERO, c.size), Color(0.004, 0.005, 0.008))
	if not car.engine_on:
		return
	var v := absf(car.speed) * 3.6
	# speed dial
	var o := Vector2(w * 0.5, 172)
	var r := 134.0
	c.draw_arc(o, r, PI * 0.80, PI * 2.20, 64, Color(0.25, 0.30, 0.38), 3.0, true)
	for i in 19:
		var a := lerpf(PI * 0.80, PI * 2.20, i / 18.0)
		var d := Vector2(cos(a), sin(a))
		c.draw_line(o + d * (r - (20 if i % 2 == 0 else 11)), o + d * (r - 2), Color(0.9, 0.92, 0.95), 3.0 if i % 2 == 0 else 1.5, true)
		if i % 4 == 0:
			c.draw_string(f, o + d * (r - 40) + Vector2(-24, 8), str(i * 10), HORIZONTAL_ALIGNMENT_CENTER, 48, 20, Color(0.85, 0.88, 0.92))
	var a := lerpf(PI * 0.80, PI * 2.20, clampf(v / 180.0, 0, 1))
	c.draw_line(o + Vector2(cos(a), sin(a)) * 46, o + Vector2(cos(a), sin(a)) * (r - 8), Color(1.0, 0.32, 0.18), 6.0, true)
	c.draw_string(f, o + Vector2(-60, 22), str(int(v + 0.3)), HORIZONTAL_ALIGNMENT_CENTER, 120, 54, Color.WHITE)
	c.draw_string(f, o + Vector2(-60, 48), "km/h", HORIZONTAL_ALIGNMENT_CENTER, 120, 17, Color(0.6, 0.65, 0.72))
	# fuel, gear, odometer
	c.draw_string(f, Vector2(48, 74), "PRND"[car.gear], HORIZONTAL_ALIGNMENT_LEFT, -1, 58, Color(0.45, 0.85, 1.0) if car.gear != PlayerCar.Gear.R else Color(1.0, 0.6, 0.2))
	var fu := car.fuel / float(car.data.tank)
	c.draw_string(f, Vector2(48, 240), "F", HORIZONTAL_ALIGNMENT_LEFT, -1, 22, Color(0.8, 0.8, 0.82))
	for i in 10:
		c.draw_rect(Rect2(76 + i * 14, 222, 10, 20), (Color(0.35, 0.85, 1.0) if fu > 0.15 else Color(1, 0.4, 0.2)) if fu * 10.0 > i else Color(0.12, 0.14, 0.18))
	c.draw_string(f, Vector2(w - 250, 240), "%d km" % int(Game.car().odo + car.odo / 1000.0), HORIZONTAL_ALIGNMENT_RIGHT, 200, 22, Color(0.8, 0.8, 0.82))
	c.draw_string(f, Vector2(w - 250, 72), Style.clock(Game.p.hour), HORIZONTAL_ALIGNMENT_RIGHT, 200, 34, Color(0.8, 0.85, 0.9))
	for k in [-1, 1]:
		var on := car.blink_on and car.blinker in [k, 2]
		var q := Vector2(w * 0.5 + k * 190, 56)
		c.draw_colored_polygon(PackedVector2Array([q + Vector2(k * 20, 0), q + Vector2(0, -15), q + Vector2(0, -6), q + Vector2(-k * 16, -6), q + Vector2(-k * 16, 6), q + Vector2(0, 6), q + Vector2(0, 15)]),
			Color(0.2, 1.0, 0.35) if on else Color(0.08, 0.11, 0.09))
	if car.head:
		c.draw_circle(Vector2(w * 0.5 - 190, 110), 9, Color(0.2, 0.9, 0.4) if car.head == 1 else Color(0.25, 0.5, 1.0))
	if car.handbrake or car.gear == PlayerCar.Gear.P:
		c.draw_circle(Vector2(w * 0.5 + 190, 110), 11, Color(1.0, 0.2, 0.15))
		c.draw_string(f, Vector2(w * 0.5 + 179, 117), "P", HORIZONTAL_ALIGNMENT_CENTER, 22, 17, Color.BLACK)
	if car.door_open:
		c.draw_string(f, Vector2(w - 250, 120), Settings.t("车门未关", "ドア開"), HORIZONTAL_ALIGNMENT_RIGHT, 200, 22, Color(1, 0.4, 0.3))


func _meter(c: Control) -> void:
	draw_meter(c, shift, c.size)


## The fare display, shared with the HUD.
static func draw_meter(c: Control, s: Shift, sz: Vector2) -> void:
	var m := s.meter
	var f: Font = Style.jp()
	var k := sz.y / 198.0
	c.draw_rect(Rect2(Vector2.ZERO, sz), Color(0.010, 0.010, 0.012))
	var col: Color = Style.STATE[m.state]
	c.draw_rect(Rect2(14 * k, 14 * k, 132 * k, 56 * k), Color(col, 0.18))
	c.draw_rect(Rect2(14 * k, 14 * k, 132 * k, 56 * k), col, false, 3.0 * k)
	c.draw_string(f, Vector2(14, 56) * k, Meter.LABEL[m.state], HORIZONTAL_ALIGNMENT_CENTER, 132 * k, int(38 * k), col)
	var on := m.state in [Meter.State.HIRED, Meter.State.PAY]
	if on and m.night:
		c.draw_string(f, Vector2(14, 104) * k, "割増", HORIZONTAL_ALIGNMENT_CENTER, 132 * k, int(26 * k), Color(1.0, 0.7, 0.2))
	var d := Style.digits()
	var amount := str(m.total() if m.state == Meter.State.PAY else m.metered()) if on else ("----" if m.state == Meter.State.OFF else "")
	var red := Color(1.0, 0.16, 0.06)
	c.draw_string(f, Vector2(168, 40) * k, "運賃", HORIZONTAL_ALIGNMENT_LEFT, -1, int(22 * k), Color(0.7, 0.7, 0.72))
	c.draw_string(d, Vector2(168, 142) * k, "88888", HORIZONTAL_ALIGNMENT_RIGHT, 408 * k, int(92 * k), Color(red, 0.06))
	c.draw_string(d, Vector2(168, 142) * k, amount, HORIZONTAL_ALIGNMENT_RIGHT, 408 * k, int(92 * k), red)
	c.draw_string(f, Vector2(582, 142) * k, "円", HORIZONTAL_ALIGNMENT_LEFT, -1, int(26 * k), Color(0.8, 0.8, 0.8))
	if on:
		c.draw_rect(Rect2(168 * k, 154 * k, 408 * k, 4 * k), Color(1, 1, 1, 0.08))
		c.draw_rect(Rect2(168 * k, 154 * k, 408 * k * m.to_next(), 4 * k), Color(1.0, 0.5, 0.1))
		c.draw_string(f, Vector2(14, 184) * k, "%.2f km" % (m.dist / 1000.0), HORIZONTAL_ALIGNMENT_LEFT, -1, int(22 * k), Color(0.7, 0.72, 0.75))
		if m.extra():
			c.draw_string(f, Vector2(168, 186) * k, "料金 +%s 円" % Shift.comma(m.extra()), HORIZONTAL_ALIGNMENT_RIGHT, 408 * k, int(22 * k), Color(0.95, 0.75, 0.3))
	else:
		c.draw_string(f, Vector2(168, 186) * k, "初乗 %.3f km %d円" % [m.tariff.base_m / 1000.0, m.tariff.base_yen], HORIZONTAL_ALIGNMENT_RIGHT, 408 * k, int(20 * k), Color(0.5, 0.52, 0.55))


func _card(c: Control) -> void:
	var f: Font = Style.jp()
	c.draw_rect(Rect2(Vector2.ZERO, c.size), Color(0.93, 0.93, 0.90))
	c.draw_rect(Rect2(0, 0, 480, 62), Color(0.05, 0.25, 0.55))
	c.draw_string(f, Vector2(0, 45), "乗 務 員 証", HORIZONTAL_ALIGNMENT_CENTER, 480, 36, Color.WHITE)
	c.draw_rect(Rect2(28, 88, 130, 166), Color(0.55, 0.68, 0.80))
	c.draw_circle(Vector2(93, 152), 34, Color(0.80, 0.62, 0.50))
	c.draw_colored_polygon(PackedVector2Array([Vector2(36, 254), Vector2(52, 206), Vector2(93, 190), Vector2(134, 206), Vector2(150, 254)]), Color(0.10, 0.12, 0.18))
	c.draw_rect(Rect2(60, 112, 66, 18), Color(0.05, 0.05, 0.08))
	var fb := Style.font(true)
	c.draw_string(fb, Vector2(180, 128), str(Game.p.name), HORIZONTAL_ALIGNMENT_LEFT, 285, 36, Color(0.05, 0.05, 0.08))
	c.draw_string(fb, Vector2(180, 176), Settings.pick(Game.RANKS[Game.rank()][1]), HORIZONTAL_ALIGNMENT_LEFT, 285, 24, Color(0.2, 0.2, 0.25))
	c.draw_string(f, Vector2(180, 214), "東都みどり交通" if not Game.owner() else "個人タクシー", HORIZONTAL_ALIGNMENT_LEFT, 285, 24, Color(0.2, 0.2, 0.25))
	c.draw_string(f, Vector2(28, 298), "登録番号 第 %06d 号" % (absi(hash(Game.p.name)) % 1000000), HORIZONTAL_ALIGNMENT_LEFT, 440, 24, Color(0.2, 0.2, 0.25))


func _ad(c: Control) -> void:
	var f: Font = Style.jp()
	var i := int(Time.get_ticks_msec() / 9000) % 3
	c.draw_rect(Rect2(Vector2.ZERO, c.size), [Color(0.04, 0.20, 0.36), Color(0.45, 0.10, 0.14), Color(0.06, 0.28, 0.18)][i])
	c.draw_string(f, Vector2(0, 120), ["シートベルトを\nお締めください", "お忘れ物に\nご注意ください", "お支払いは\nカード・IC・QRで"][i].get_slice("\n", 0), HORIZONTAL_ALIGNMENT_CENTER, 480, 44, Color.WHITE)
	c.draw_string(f, Vector2(0, 186), ["シートベルトを\nお締めください", "お忘れ物に\nご注意ください", "お支払いは\nカード・IC・QRで"][i].get_slice("\n", 1), HORIZONTAL_ALIGNMENT_CENTER, 480, 44, Color.WHITE)


func _nav_strip(c: Control) -> void:
	draw_turn(c, shift, Rect2(0, 0, c.size.x, 74), 1.0)
	c.draw_rect(Rect2(0, c.size.y - 34, c.size.x, 34), Color(0, 0, 0, 0.6))
	c.draw_string(Style.font(true), Vector2(12, c.size.y - 9), shift.loc.road(), HORIZONTAL_ALIGNMENT_LEFT, 420, 22, Color.WHITE)
	if shift.nav.active:
		c.draw_string(Style.font(true), Vector2(c.size.x - 232, c.size.y - 9), Style.km(shift.nav.left), HORIZONTAL_ALIGNMENT_RIGHT, 220, 22, Color(0.5, 0.85, 1.0))


## Banner with the next turn.
static func draw_turn(c: Control, s: Shift, r: Rect2, k: float) -> void:
	if not s.nav.active or s.nav.ways.is_empty():
		return
	c.draw_rect(r, Color(0.04, 0.30, 0.20, 0.95))
	var o := r.position + Vector2(r.size.y * 0.5, r.size.y * 0.5)
	arrow(c, o, r.size.y * 0.34, s.nav.next_turn)
	var f := Style.font(true)
	c.draw_string(f, r.position + Vector2(r.size.y, r.size.y * 0.47), Style.km(s.nav.next_dist), HORIZONTAL_ALIGNMENT_LEFT, -1, int(r.size.y * 0.42), Color.WHITE)
	c.draw_string(f, r.position + Vector2(r.size.y, r.size.y * 0.86), s.nav.next_name, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - r.size.y - 8, int(r.size.y * 0.28), Color(0.85, 0.95, 0.9))


static func arrow(c: Control, o: Vector2, r: float, turn: int) -> void:
	var w := r * 0.30
	var col := Color.WHITE
	match turn:
		RoadGraph.LEFT, RoadGraph.RIGHT:
			var k := float(turn)
			c.draw_polyline(PackedVector2Array([o + Vector2(-k * r * 0.45, r), o + Vector2(-k * r * 0.45, -r * 0.2), o + Vector2(k * r * 0.3, -r * 0.2)]), col, w, true)
			c.draw_colored_polygon(PackedVector2Array([o + Vector2(k * r, -r * 0.2), o + Vector2(k * r * 0.25, -r * 0.75), o + Vector2(k * r * 0.25, r * 0.35)]), col)
		RoadGraph.UTURN:
			c.draw_arc(o + Vector2(0, -r * 0.2), r * 0.5, PI, TAU, 16, col, w, true)
			c.draw_line(o + Vector2(r * 0.5, -r * 0.2), o + Vector2(r * 0.5, r), col, w, true)
			c.draw_colored_polygon(PackedVector2Array([o + Vector2(-r * 0.5, r), o + Vector2(-r, r * 0.2), o + Vector2(0, r * 0.2)]), col)
		_:
			c.draw_line(o + Vector2(0, r), o + Vector2(0, -r * 0.3), col, w, true)
			c.draw_colored_polygon(PackedVector2Array([o + Vector2(0, -r), o + Vector2(-r * 0.55, -r * 0.2), o + Vector2(r * 0.55, -r * 0.2)]), col)
