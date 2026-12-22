class_name PlayerCar
extends RigidBody3D
## Raycast car: four sprung wheels, friction-circle tyres, automatic gearbox.

signal bumped(speed: float, what: Node)

enum Gear {P, R, N, D}
const REST := 0.115             # static spring compression
const TRAVEL := 0.10
const G := 9.81

var id := "jpntaxi"
var car: CarModel
var data := {}
var spec := {}

# driver input, all -1..1 or 0..1
var throttle := 0.0
var brake := 0.0
var steer := 0.0
var handbrake := false
var gear := Gear.P
var head := 0                   # 0 off, 1 low, 2 high
var blinker := 0                # -1 left, 1 right, 2 hazard
var engine_on := true

var speed := 0.0                # m/s along the car, + forward
var accel := Vector2.ZERO       # smoothed lateral, longitudinal acceleration in g
var jerk := 0.0
var rpm := 700.0
var ratio := 1                  # simulated gear for sound and feel
var slip := 0.0                 # how hard the tyres are sliding, 0..1
var wheel_angle := 0.0          # road wheel angle
var fuel := 40.0
var odo := 0.0
var trip_use := 0.0
var damage := 0.0               # 0 fine .. 1 wreck
var dirt := 0.15
var door := 0.0
var door_open := false
var grip := 1.0
var load_kg := 0.0
var on_ground := 0
var limiter := 0.0
var blink_on := false
var rumble := 0.0

var _mu := 0.95
var _comp := PackedFloat32Array([0, 0, 0, 0])
var _spin := PackedFloat32Array([0, 0, 0, 0])
var _vis := PackedFloat32Array([0, 0, 0, 0])
var _last_v := Vector3.ZERO
var _blink := 0.0
var _query := PhysicsRayQueryParameters3D.new()
var _heads: Array[SpotLight3D] = []
var _hit_cool := 0.0
var touch := Vector3.ZERO          # last point of contact


func setup(p_id: String, livery: String, plate := 0, company := 0) -> void:
	id = p_id
	data = Catalog.CARS[id]
	car = CarModel.new().build(id, livery, true, plate, company)
	spec = car.spec
	add_child(car)
	mass = data.mass
	var w: float = spec.width
	var l: float = spec.length
	var h: float = spec.height
	center_of_mass_mode = CENTER_OF_MASS_MODE_CUSTOM
	center_of_mass = Vector3(0, 0.50, 0)
	inertia = Vector3(l * l + h * h, l * l + w * w, w * w + h * h) * mass / 12.0 * Vector3(1.0, 1.0, 1.25)
	collision_layer = 4
	collision_mask = 2 | 8
	continuous_cd = true
	contact_monitor = true
	max_contacts_reported = 4
	can_sleep = false
	linear_damp_mode = DAMP_MODE_REPLACE
	angular_damp_mode = DAMP_MODE_REPLACE
	angular_damp = 0.3
	for b: Array in [[Vector3(w * 0.97, h * 0.38, l * 0.98), h * 0.38], [Vector3(w * 0.84, h * 0.42, l * 0.52), h * 0.76]]:
		var cs := CollisionShape3D.new()
		var s := BoxShape3D.new()
		s.size = b[0]
		cs.shape = s
		cs.position = Vector3(0, b[1], (-spec.front + -spec.rear) * 0.5)
		add_child(cs)
	var pm := PhysicsMaterial.new()
	pm.friction = 0.35
	pm.bounce = 0.05
	physics_material_override = pm
	fuel = data.tank * 0.8
	_query.collision_mask = 1
	_query.exclude = [get_rid()]
	for k in [-1, 1]:
		var s := SpotLight3D.new()
		s.position = Vector3(k * w * 0.36, 0.68, -spec.front + 0.05)
		s.rotation = Vector3(deg_to_rad(-3.2), deg_to_rad(-k * 1.5 + 1.5), 0)
		s.spot_range = 62.0
		s.spot_angle = 34.0
		s.spot_attenuation = 0.8
		s.spot_angle_attenuation = 0.5
		s.light_color = Color(0.95, 0.97, 1.0)
		s.shadow_enabled = k == 1
		s.visible = false
		add_child(s)
		_heads.append(s)


func place(p: Vector3, dir: Vector3) -> void:
	var b := Basis.looking_at(dir, Vector3.UP)
	global_transform = Transform3D(b, p + Vector3(0, 0.02, 0))
	linear_velocity = Vector3.ZERO
	angular_velocity = Vector3.ZERO
	_last_v = Vector3.ZERO
	accel = Vector2.ZERO
	reset_physics_interpolation()


func forward() -> Vector3:
	return -global_basis.z


func _physics_process(dt: float) -> void:
	if car == null or freeze:
		return
	var space := get_world_3d().direct_space_state
	var gt := global_transform
	var up := gt.basis.y
	var fwd := -gt.basis.z
	var com := gt * center_of_mass
	speed = linear_velocity.dot(fwd)
	var sp := absf(speed)

	# speed sensitive steering lock with a little lag from the column
	var lock := lerpf(deg_to_rad(38), deg_to_rad(5.0), clampf(sp / 32.0, 0.0, 1.0) ** 0.55)
	wheel_angle = move_toward(wheel_angle, -steer * lock, dt * lerpf(1.5, 0.45, clampf(sp / 25.0, 0, 1)))

	var tot := mass + load_kg
	var drive := _drive(sp, tot)
	var brk := brake * tot * G * 1.05
	if handbrake or gear == Gear.P:
		brk = maxf(brk, tot * G * 0.6)
	_mu = 0.98 * grip
	var wb: float = spec.wheelbase
	var tr: float = spec.track
	var rad: float = spec.tyre
	var k_s := tot * G / 4.0 / REST
	var c_s := 2.0 * 0.38 * sqrt(k_s * tot / 4.0)
	on_ground = 0
	var worst := 0.0
	var prev := _comp.duplicate()
	for i in 4:
		var side := -1.0 if i % 2 == 0 else 1.0
		var front := i < 2
		var lp := Vector3(side * tr * 0.5, rad + 0.30, (-0.5 if front else 0.5) * wb)
		var from := gt * lp
		_query.from = from
		_query.to = from - up * (0.30 + rad + REST)
		var hit := space.intersect_ray(_query)
		var c := -REST
		if hit:
			c = 0.30 + rad - from.distance_to(hit.position)
		_vis[i] = lerpf(_vis[i], clampf(c, -REST, TRAVEL), 1.0 - exp(-dt * 40.0))
		if not hit:
			_comp[i] = -REST
			_wheel(i, front, dt, sp)
			continue
		on_ground += 1
		var vel := (c - prev[i]) / dt
		_comp[i] = c
		var n: Vector3 = hit.normal
		if n.y < 0.0:
			n = -n
		var other := prev[i ^ 1]
		var load := k_s * (c + REST) + c_s * clampf(vel, -1.5, 1.5) + (c - other) * k_s * 0.55
		if c > TRAVEL:
			load += (c - TRAVEL) * k_s * 8.0
		load = clampf(load, 0.0, tot * G * 1.6)
		var cp: Vector3 = hit.position
		var v := linear_velocity + angular_velocity.cross(cp - com)
		var f := fwd
		if front:
			f = f.rotated(up, wheel_angle)
		f = (f - n * f.dot(n)).normalized()
		var s := f.cross(n)
		var vl := v.dot(f)
		var vs := v.dot(s)
		# longitudinal: engine, brakes, rolling resistance
		var driven := front if data.drive == "front" else not front
		var fx := drive * 0.5 if driven else 0.0
		var stop := absf(vl) * tot * 0.25 / dt * 0.55
		var bias := 0.62 if front else 0.38
		fx -= signf(vl) * minf(brk * bias * 0.5 + load * 0.012, stop)
		# lateral: brush-like curve on the slip angle, velocity cancelling at walking pace
		var a := atan2(absf(vs), absf(vl) + 0.6)
		var cap := _mu * load * sin(1.45 * atan(10.5 * a)) if sp > 1.5 else _mu * load
		var fy := -signf(vs) * minf(absf(vs) * tot * 0.25 / dt * 0.45, absf(cap))
		var lim := _mu * load
		var m := sqrt(fx * fx + fy * fy)
		if m > lim:
			worst = maxf(worst, (m - lim) / maxf(lim, 1.0))
			fx *= lim / m
			fy *= lim / m
		if sp > 4.0:
			worst = maxf(worst, smoothstep(0.10, 0.28, a))
		apply_force(n * load + f * fx + s * fy, cp - gt.origin)
		_wheel(i, front, dt, vl)
	slip = lerpf(slip, clampf(worst, 0.0, 1.0), 1.0 - exp(-dt * 14.0))
	apply_central_force(-linear_velocity * linear_velocity.length() * 0.42)
	apply_central_force(Vector3(0, -load_kg * G, 0))
	_feel(dt, gt)
	_lamps(dt)
	door = move_toward(door, 1.0 if door_open else 0.0, dt / (1.6 if spec.door == "slide" else 0.9))
	car.set_door(door)
	odo += sp * dt
	_hit_cool -= dt


func _wheel(i: int, front: bool, dt: float, v: float) -> void:
	_spin[i] = fposmod(_spin[i] + v / spec.tyre * dt, TAU)
	car.set_wheel(i, spec.tyre + _vis[i], wheel_angle if front else 0.0, _spin[i])


## Traction force at the driven axle.
func _drive(sp: float, tot: float) -> float:
	var out := 0.0
	var on := engine_on and fuel > 0.0
	var v := maxf(sp, 0.1)
	var p: float = data.power * (1.0 - 0.45 * damage)
	var top := 41.0 if gear == Gear.D else 6.5
	if on and gear in [Gear.D, Gear.R] and sp < top:
		var pedal := throttle * throttle * 0.45 + throttle * 0.55
		out = pedal * minf(data.force * (1.0 - 0.3 * damage), p / v)
		# torque converter creep
		if brake < 0.05 and not handbrake:
			out += maxf(0.0, 1.0 - sp / 2.2) * tot * 0.55
	# engine braking
	if throttle < 0.02 and gear == Gear.D and speed > 3.0:
		out -= tot * 0.28
	if gear == Gear.R:
		out = -out
		if speed > 0.5:
			out = minf(out, 0.0)
	_engine(sp, on)
	# consumption: idling plus work done at the wheels, in litres
	if on:
		var per_joule: float = data.use / 1000.0 / 620.0
		var used := (per_joule * absf(out) * sp + (0.0 if data.gears == 0 else 0.00022)) * get_physics_process_delta_time()
		fuel = maxf(fuel - used, 0.0)
		trip_use += used
	return out


func _engine(sp: float, on: bool) -> void:
	if not on:
		rpm = move_toward(rpm, 0.0, 20.0)
		return
	var target := 720.0
	if data.gears == 0:         # hybrid with planetary CVT
		ratio = 1
		target = 0.0 if sp < 4.0 and throttle < 0.25 else 1000.0 + throttle * 2700.0 + sp * 22.0
		if sp < 1.0 and throttle < 0.02:
			target = 0.0
	else:
		var g: Array[float] = [118.0, 66.0, 43.0, 30.0]
		var x := sp * g[ratio - 1] * 1.55
		if x > 2300.0 + throttle * 2600.0 and ratio < 4:
			ratio += 1
		elif x < 1150.0 + throttle * 900.0 and ratio > 1:
			ratio -= 1
		target = maxf(sp * g[ratio - 1] * 1.55, 720.0 + throttle * 900.0 * float(sp < 6.0))
	rpm = lerpf(rpm, target, 0.035)


func _feel(dt: float, gt: Transform3D) -> void:
	var a := (linear_velocity - _last_v) / dt
	_last_v = linear_velocity
	var loc := Vector2(a.dot(gt.basis.x), a.dot(-gt.basis.z)) / G
	loc = loc.limit_length(3.0)
	var was := accel
	accel = accel.lerp(loc, 1.0 - exp(-dt * 7.0))
	jerk = lerpf(jerk, ((accel - was) / dt).length(), 1.0 - exp(-dt * 6.0))


func _integrate_forces(state: PhysicsDirectBodyState3D) -> void:
	for i in state.get_contact_count():
		touch = state.get_contact_local_position(i)
		var n := state.get_contact_local_normal(i)
		var v := absf(state.get_contact_local_velocity_at_position(i).dot(n) - state.get_contact_collider_velocity_at_position(i).dot(n))
		if v > 0.6 and _hit_cool <= 0.0:
			_hit_cool = 0.8
			damage = clampf(damage + maxf(v - 0.8, 0.0) * 0.022, 0.0, 1.0)
			rumble = clampf(v / 8.0, 0.2, 1.0)
			bumped.emit.call_deferred(v, state.get_contact_collider_object(i))


func _lamps(dt: float) -> void:
	_blink = fmod(_blink + dt, 0.70) if blinker != 0 else 0.0
	blink_on = blinker != 0 and _blink < 0.36
	var b := 1.0 if blink_on else 0.0
	var tail := 0.18 if head > 0 else 0.0
	if brake > 0.03:
		tail = 1.0
	car.set_lights(Vector4(head, tail, b if blinker in [-1, 2] else 0.0, b if blinker in [1, 2] else 0.0))
	for h in _heads:
		h.visible = head > 0
		h.light_energy = 9.0 if head == 1 else 16.0
		h.spot_range = 55.0 if head == 1 else 110.0
		h.rotation.x = deg_to_rad(-3.4 if head == 1 else -0.8)
	car.set_dirt(dirt)
	car.set_steering(wheel_angle * 11.0)
