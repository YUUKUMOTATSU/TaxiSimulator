class_name NavMap
extends Control
## Moving map: the HUD panel, the screen in the car and the full map all use it.

var shift: Shift
var zoom := 0.55                # pixels per metre
var centre := Vector2.ZERO
var angle := 0.0
var follow := true
var heading_up := true
var labels := false
var dark := true
var pivot := Vector2(0.5, 0.68)
var target_zoom := 0.55
var _world := Node2D.new()
var _mats := {}
var _route: MeshInstance2D
var _over := Control.new()
var _line_n := -1


func setup(s: Shift) -> void:
	shift = s
	clip_contents = true
	var bg := ColorRect.new()
	bg.color = Color(0.085, 0.10, 0.13) if dark else Color(0.93, 0.92, 0.88)
	bg.set_anchors_preset(PRESET_FULL_RECT)
	bg.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(bg)
	add_child(_world)
	var m := MapMesh.of(s.city)
	for n in ["water", "grass"]:
		if m.has(n):
			var i := MeshInstance2D.new()
			i.mesh = m[n]
			i.modulate = {"water": Color(0.10, 0.20, 0.33), "grass": Color(0.09, 0.17, 0.13)}[n] if dark else {"water": Color(0.62, 0.78, 0.92), "grass": Color(0.76, 0.88, 0.70)}[n]
			_world.add_child(i)
	var cols: Array = [Color(0.20, 0.23, 0.28), Color(0.27, 0.31, 0.37), Color(0.42, 0.45, 0.50), Color(0.30, 0.46, 0.40)] if dark else [Color(1, 1, 1), Color(1, 1, 1), Color(0.99, 0.87, 0.55), Color(0.55, 0.75, 0.62)]
	for k in 4:
		_world.add_child(_lines(m["road%d" % k], "road%d" % k, cols[k], [0.6, 1.1, 1.8, 1.8][k], [2.2, 3.2, 6.0, 5.0][k]))
	_route = _lines(ArrayMesh.new(), "route", Color(0.22, 0.62, 1.0), 3.2, 4.0)
	_world.add_child(_route)
	_over.set_anchors_preset(PRESET_FULL_RECT)
	_over.mouse_filter = MOUSE_FILTER_IGNORE
	_over.draw.connect(_draw_over)
	add_child(_over)


func _lines(mesh: Mesh, key: String, c: Color, px: float, m: float) -> MeshInstance2D:
	var i := MeshInstance2D.new()
	i.mesh = mesh
	var s := ShaderMaterial.new()
	s.shader = load("res://shaders/map_line.gdshader")
	s.set_shader_parameter("tint", c)
	s.set_shader_parameter("half_px", px)
	s.set_shader_parameter("metres", m)
	i.material = s
	_mats[key] = s
	return i


func to_screen(p: Vector3) -> Vector2:
	return _world.transform * Vector2(p.x, p.z)


func to_world(q: Vector2) -> Vector2:
	return _world.transform.affine_inverse() * q


func _process(dt: float) -> void:
	if shift == null or shift.car == null or not is_visible_in_tree():
		return
	var c := shift.car
	if follow:
		centre = Vector2(c.global_position.x, c.global_position.z)
		var v := absf(c.speed)
		if heading_up:
			target_zoom = lerpf(0.95, 0.38, clampf(v / 22.0, 0.0, 1.0)) * size.x / 420.0
			if shift.nav.active and shift.nav.next_dist < 160.0:
				target_zoom *= 1.35
			var f := c.forward()
			angle = lerp_angle(angle, -atan2(f.x, -f.z), 1.0 - exp(-dt * 5.0))
		zoom = lerpf(zoom, target_zoom, 1.0 - exp(-dt * 1.5))
	if not heading_up:
		angle = 0.0
	var piv := size * (pivot if heading_up else Vector2(0.5, 0.5))
	_world.transform = Transform2D(angle, Vector2(zoom, zoom), 0.0, piv) * Transform2D(0.0, -centre)
	for k: String in _mats:
		_mats[k].set_shader_parameter("scale", zoom)
	_world.get_child(_world.get_child_count() - 5).visible = zoom > 0.10
	var n := shift.nav.line.size() if shift.nav.active else 0
	var key := n * 1000003 + (int(shift.nav.line[0].x) if n else 0)
	if key != _line_n:
		_line_n = key
		_route.mesh = MapMesh.strip(shift.nav.line) if n else ArrayMesh.new()
	_over.queue_redraw()


func _draw_over() -> void:
	if shift == null or shift.car == null:
		return
	var f := Style.font(true)
	var o := _over
	if zoom > 0.16:
		for st: Dictionary in shift.city.meta.stands:
			if st.has("p") or true:
				var p := to_screen(shift.city.graph.node[0] if false else _pt(st))
				if Rect2(Vector2.ZERO, size).has_point(p):
					_badge(p, "T", Color(0.95, 0.72, 0.1), Color.BLACK)
					if labels:
						o.draw_string(f, p + Vector2(12, 5), st.n, HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Style.TEXT)
		for q in shift._pois:
			var p := to_screen(q.p)
			if Rect2(Vector2.ZERO, size).has_point(p):
				_badge(p, "油" if q.k == "fuel" else "便", Color(0.85, 0.25, 0.2) if q.k == "fuel" else Color(0.15, 0.55, 0.35), Color.WHITE)
	var gp := to_screen(shift.city.graph.point(int(shift.city.meta.garage.e), float(shift.city.meta.garage.s)))
	if Rect2(Vector2.ZERO, size).grow(-8).has_point(gp):
		_badge(gp, "営", Color(0.3, 0.4, 0.9), Color.WHITE)
	for x in shift.hailers:
		if x.state == Shift.Look.STAND and x.ride and shift.meter.state == Meter.State.VACANT and x.fig.position.distance_to(shift.car.position) < 120.0:
			var p := to_screen(x.pos)
			o.draw_circle(p, 7.0 + 2.0 * sin(Time.get_ticks_msec() * 0.008), Color(1.0, 0.75, 0.1, 0.45))
			o.draw_circle(p, 5.0, Color(1.0, 0.8, 0.15))
	if shift.nav.active:
		var p := to_screen(shift.nav.target)
		var r := Rect2(Vector2(12, 12), size - Vector2(24, 24))
		var q := p.clamp(r.position, r.end)
		o.draw_circle(q, 10.0, Color(0.95, 0.25, 0.2))
		o.draw_circle(q, 4.0, Color.WHITE)
	# own car
	var me := to_screen(shift.car.global_position)
	var fw := shift.car.forward()
	var a := atan2(fw.x, -fw.z) + angle
	var tri := PackedVector2Array([Vector2(0, -13), Vector2(9, 10), Vector2(0, 5), Vector2(-9, 10)])
	o.draw_set_transform(me, a, Vector2.ONE * (1.25 if size.x > 600 else 1.0))
	o.draw_colored_polygon(tri, Color(1, 1, 1))
	o.draw_polyline(PackedVector2Array([tri[0], tri[1], tri[2], tri[3], tri[0]]), Color(0.1, 0.35, 0.8), 2.0, true)
	o.draw_set_transform(Vector2.ZERO)


func _pt(st: Dictionary) -> Vector3:
	if not st.has("p"):
		st.p = shift.city.graph.point(int(st.e), float(st.s))
	return st.p


func _badge(p: Vector2, t: String, c: Color, ink: Color) -> void:
	_over.draw_circle(p, 9.0, c)
	_over.draw_string(Style.font(true), p + Vector2(-7, 5), t, HORIZONTAL_ALIGNMENT_CENTER, 14, 12, ink)
