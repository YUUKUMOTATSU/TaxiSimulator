class_name Bot
extends Node
## Law-abiding automatic driver, used to play whole duties in tests.

var shift: Shift
var car: PlayerCar
var ghost := NpcCar.new()
var path: LanePath
var hint := 0
var lost := 0.0
var stuck := 0.0
var meter_ok := true
var _t := 0.0
var _goal := -1
var _near := 0.0
var active := true
var _wedge := 0.0
var _back := 0.0


func setup(s: Shift) -> void:
	shift = s
	car = s.car
	ghost.half = car.spec.length * 0.5
	ghost.length = car.spec.length
	ghost.width = car.spec.width
	ghost.desire = 0.94
	add_child(ghost)
	s.nav.found.connect(_route)
	_wander()


func _wander() -> void:
	path = LanePath.new(shift.city.graph)
	path.add_way(shift.loc.way, 0, shift.loc.s)
	ghost.path = path
	ghost.s = 0.0
	ghost.passed.clear()
	_goal = -1


func _route() -> void:
	var g := shift.city.graph
	var n := shift.nav
	path = LanePath.new(g)
	var w0 := n.ways[0]
	# keep the lane the car is in, then get ready for the first turn
	var here := 0
	for q in g.lanes(w0):
		if absf(g.lane_offset(w0, q) - shift.loc.off) < absf(g.lane_offset(w0, here) - shift.loc.off):
			here = q
	path.add_way(w0, _lane_for(n.ways, 0), minf(shift.loc.s, g.length(w0 >> 1) - g.trim_end(w0) - 0.5), here)
	for i in range(1, n.ways.size()):
		var x := n.ways[i]
		if g.internal(x >> 1):
			continue
		var t := g.turn(path.way, x)
		# choose the lane that suits the turn after this one
		var k := _lane_for(n.ways, i)
		var into := mini(path.lane, maxi(g.lanes(x) - 1, 0))
		if t == RoadGraph.LEFT:
			into = 0
		elif t != RoadGraph.STRAIGHT:
			into = maxi(g.lanes(x) - 1, 0)
		path.connect_to(x, into, t, k)
	ghost.path = path
	ghost.s = 0.0
	ghost.passed.clear()
	_goal = n.target_way


func _lane_for(ways: PackedInt32Array, i: int) -> int:
	var g := shift.city.graph
	for j in range(i + 1, ways.size()):
		if not g.internal(ways[j] >> 1):
			return maxi(g.lanes(ways[i]) - 1, 0) if g.turn(ways[i], ways[j]) in [RoadGraph.RIGHT, RoadGraph.UTURN] else 0
	return 0


func _project(p: Vector3) -> float:
	var best := 1e9
	var out := ghost.s
	var s := maxf(ghost.s - 6.0, 0.0)
	while s < minf(ghost.s + 14.0, path.total()):
		var q := path.at(s)
		var d := Vector2(q.x - p.x, q.z - p.z).length()
		if d < best:
			best = d
			out = s
		s += 0.5
	lost = best
	return out


func _physics_process(dt: float) -> void:
	if shift == null or not active or not shift.ready_to_drive:
		return
	_t += dt
	var P := Shift.Phase
	if _goal >= 0 and not shift.nav.active:
		_wander()
	if shift.offer and shift.offer_t < 13.0:
		shift.accept()
	if meter_ok:
		if shift.phase == P.METER or shift.phase == P.STOPPED:
			shift.press_meter()
	if shift.phase == P.CRUISE and shift.meter.state == Meter.State.OFF:
		shift.press_meter()
	car.gear = PlayerCar.Gear.D
	car.head = 1 if shift.city.sky.night > 0.3 or shift.city.sky.rain_now > 0.2 else 0
	ghost.global_position = car.global_position
	ghost.fwd = car.forward()
	ghost.v = maxf(car.speed, 0.0)
	ghost.s = _project(car.global_position)
	if lost > 7.0:
		_near += dt
		if _near > 4.0:
			_near = 0.0
			shift.tow(false)
			if shift.nav.active:
				shift.nav.ways = PackedInt32Array()
				shift.nav._off = 99.0
			else:
				_wander()
	if _t > 0.1:
		_t = 0.0
		shift.traffic._think(ghost, 0.0)
		for w in shift.people.walkers:
			var r := w.fig.position - car.global_position
			if r.length_squared() < 200.0:
				var a := r.dot(car.forward())
				if a > 1.0 and absf(r.dot(RoadGraph.left_of(car.forward()))) < 1.7:
					ghost.stop_at = minf(ghost.stop_at, maxf(a - 3.6, 0.0))
		if shift.phase in [P.WAIT_PAX, P.BOARD, P.PAYING, P.ALIGHT, P.METER, P.STOPPED]:
			ghost.stop_at = 0.0
		elif _goal >= 0:
			var q := shift.nav.target - car.global_position
			var a := q.dot(car.forward())
			if q.length() < 90.0 and shift.loc.way == shift.nav.target_way or q.length() < 24.0:
				ghost.stop_at = minf(ghost.stop_at, maxf(a - 1.0, 0.0))
		elif shift.phase == P.CRUISE and shift.meter.state == Meter.State.VACANT:
			for x in shift.hailers:
				var q := x.pos - car.global_position
				var a := q.dot(car.forward())
				if x.state == Shift.Look.STAND and a > -2.0 and a < 70.0 and absf(q.dot(RoadGraph.left_of(car.forward()))) < 8.0:
					ghost.stop_at = minf(ghost.stop_at, maxf(a - 0.5, 0.0))
	# do not swing over while somebody is alongside
	var ahead := (path.at(minf(ghost.s + 9.0, path.total())) - car.global_position).dot(RoadGraph.left_of(car.forward()))
	if absf(ahead) > 0.7:
		for x in shift.traffic.near(car.global_position, 12.0):
			var q := x.global_position - car.global_position
			var l := q.dot(RoadGraph.left_of(car.forward()))
			if absf(q.dot(car.forward())) < 8.5 and l * signf(ahead) > 0.8 and absf(l) < 4.6 and ghost.wait < 6.0 and x.fwd.dot(car.forward()) > 0.5:
				ghost.stop_at = minf(ghost.stop_at, 3.0)
	ghost.acc = car.accel.y * 9.81
	var v0 := ghost.v
	var gap := ghost.target_gap
	var stop := ghost.stop_at
	shift.traffic._move(ghost, 0.35)
	ghost.target_gap = gap - v0 * dt + ghost.gap_v * dt
	ghost.stop_at = stop - v0 * dt
	var want := (ghost.v - v0) / 0.35
	if ghost.stop_at < 0.6 and v0 < 1.5:
		want = minf(want, -1.5)
	car.throttle = clampf(want * 0.40 + (0.08 if want > 0.0 else 0.0), 0.0, 0.75)
	car.brake = clampf(-want * 0.105, 0.0, 1.0) if want < -0.25 else 0.0
	if v0 < 0.3 and want <= 0.05:
		car.brake = 0.5
		car.throttle = 0.0
	# wedged against something: back out and try again
	_wedge = _wedge + dt if v0 < 0.15 and car.throttle > 0.2 else 0.0
	if _wedge > 3.0:
		_back = 2.2
		print("  %5.0fs  wedged at %s touch %s lost %.1f way %d s %.1f lanes %d class %d width kerb %.1f path %s" % [shift._t, car.global_position, car.to_local(car.touch), lost, shift.loc.way, shift.loc.s, shift.city.graph.lanes(shift.loc.way),
			shift.city.graph.cls(shift.loc.way >> 1), shift.city.graph.kerb(shift.loc.way), car.to_local(path.at(minf(ghost.s + 4.0, path.total())))])
		_wedge = 0.0
	if _back > 0.0:
		_back -= dt
		car.gear = PlayerCar.Gear.R if _back > 0.4 else PlayerCar.Gear.D
		car.throttle = 0.35 if _back > 0.4 else 0.0
		car.brake = 0.0 if _back > 0.4 else 0.6
	# pure pursuit
	var look := clampf(3.6 + v0 * 0.55, 4.0, 16.0)
	var q := path.at(minf(ghost.s + look, path.total())) - (car.global_position - car.forward() * float(car.spec.wheelbase) * 0.5)
	var a := car.forward().signed_angle_to(Vector3(q.x, 0, q.z).normalized(), Vector3.UP)
	var ang := atan2(2.0 * float(car.spec.wheelbase) * sin(a), maxf(q.length(), 1.0))
	var lock := lerpf(deg_to_rad(38), deg_to_rad(5.0), clampf(v0 / 32.0, 0.0, 1.0) ** 0.55)
	car.steer = clampf(-ang / lock, -1.0, 1.0) * (-0.6 if _back > 0.0 else 1.0)
	car.blinker = {RoadGraph.LEFT: -1, RoadGraph.RIGHT: 1}.get(ghost.turn, 0)
	stuck = stuck + dt if v0 < 0.2 and shift.phase not in [P.WAIT_PAX, P.BOARD, P.PAYING, P.ALIGHT] else 0.0
