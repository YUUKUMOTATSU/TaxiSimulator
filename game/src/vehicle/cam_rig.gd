class_name CamRig
extends Camera3D
## Driver's eyes, bonnet camera and two chase cameras.

enum {COCKPIT, BONNET, CHASE, FAR_CHASE}
var car: PlayerCar
var mode := CHASE
var yaw := 0.0
var pitch := 0.0
var _idle := 0.0
var _heading := 0.0
var _dist := 6.5
var _head := Vector3.ZERO
var _shake := 0.0
var active := true
signal mode_changed(inside: bool)


func attach(c: PlayerCar) -> void:
	car = c
	near = 0.06
	far = 9000.0
	physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	process_priority = 10
	_heading = c.global_rotation.y
	set_mode(mode)
	make_current()


func set_mode(m: int) -> void:
	mode = m % 4
	yaw = 0.0
	pitch = 0.0
	Audio.inside = mode == COCKPIT
	mode_changed.emit(mode == COCKPIT)


func shake(v: float) -> void:
	_shake = maxf(_shake, clampf(v * 0.03, 0.0, 0.25))


func _process(dt: float) -> void:
	if car == null:
		return
	var l := Controls.take_look(dt) if active else Vector2.ZERO
	yaw -= l.x
	pitch = clampf(pitch - l.y, -1.1, 0.9)
	_idle = 0.0 if l.length() > 0.0005 else _idle + dt
	if _idle > (0.35 if Controls.pad else 2.2) and absf(car.speed) > 1.5:
		yaw = lerpf(yaw, 0.0, 1.0 - exp(-dt * 3.0))
		pitch = lerpf(pitch, 0.0, 1.0 - exp(-dt * 3.0))
	var back := active and Input.is_action_pressed("look_back")
	var gt := car.get_global_transform_interpolated()
	_shake = move_toward(_shake, 0.0, dt * 0.5)
	var sh := Vector3(randf() - 0.5, randf() - 0.5, 0) * _shake
	fov = Settings.fov if mode < CHASE else Settings.fov - 10.0
	match mode:
		COCKPIT:
			yaw = clampf(yaw, -2.5, 2.5)
			var e: Array = car.spec.eye
			var want := Vector3(-car.accel.x * 0.05, 0.0, car.accel.y * 0.05)
			_head = _head.lerp(want.limit_length(0.06), 1.0 - exp(-dt * 6.0))
			var y := yaw - car.steer * 0.10 * clampf(1.0 - absf(car.speed) / 25.0, 0.0, 1.0)
			if back:
				y = PI * 0.88
			var side := Vector3(-0.12 * clampf(absf(y) - 1.6, 0.0, 1.0) * signf(-y), 0, 0)
			global_transform = gt * Transform3D(Basis.from_euler(Vector3(pitch - 0.125, y, -car.accel.x * 0.02)), Vector3(e[0], e[1] + 0.02, e[2] + 0.10) + _head + side + sh * 0.3)
		BONNET:
			var p := Vector3(0, car.spec.height * 0.62 + 0.18, -car.spec.front + 1.05)
			global_transform = gt * Transform3D(Basis.from_euler(Vector3(pitch - 0.04, yaw + (PI if back else 0.0), 0)), p + sh * 0.3)
		_:
			var f := -gt.basis.z
			var h := atan2(-f.x, -f.z)
			if car.speed < -0.8:
				pass
			_heading = lerp_angle(_heading, h, 1.0 - exp(-dt * (4.5 if absf(car.speed) > 1.0 else 2.5)))
			var a := _heading + yaw + (PI if back else 0.0)
			var d: float = (5.6 if mode == CHASE else 9.5) + car.spec.length * 0.28 + absf(car.speed) * 0.03
			var up: float = car.spec.height * (0.72 if mode == CHASE else 1.0)
			var o := gt.origin + Vector3(0, up, 0)
			var dir := Vector3(sin(a) * cos(pitch - 0.20), -sin(pitch - 0.20), cos(a) * cos(pitch - 0.20))
			var q := PhysicsRayQueryParameters3D.create(o, o + dir * (d + 0.4), 3, [car.get_rid()])
			var hit := get_world_3d().direct_space_state.intersect_ray(q)
			var room: float = maxf(o.distance_to(hit.position) - 0.4, 1.2) if hit else d
			_dist = minf(room, lerpf(_dist, d, 1.0 - exp(-dt * 4.0)))
			var pos := o + dir * _dist
			look_at_from_position(pos + sh, o + Vector3(0, 0.25, 0) - dir * 2.0)
