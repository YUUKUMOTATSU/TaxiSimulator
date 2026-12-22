class_name Traffic
extends Node3D
## Background traffic around the player: spawning, car following, signals and
## right of way. Vehicles steer along LanePath and never use the physics solver.

const NEAR := 95.0
const SPAWN_IN := 120.0
const SPAWN_OUT := 270.0
const GONE := 330.0
const MIX := [["compact", 0.20], ["kei", 0.19], ["prius", 0.17], ["hiace", 0.10], ["truck", 0.09], ["keitruck", 0.05],
	["bus", 0.03], ["jpntaxi", 0.10], ["comfort", 0.02], ["crown", 0.03], ["alphard", 0.05]]
const PAINT := [Color(0.80, 0.80, 0.79), Color(0.80, 0.80, 0.79), Color(0.86, 0.86, 0.86), Color(0.012, 0.012, 0.014), Color(0.02, 0.02, 0.022),
	Color(0.40, 0.42, 0.44), Color(0.26, 0.27, 0.29), Color(0.10, 0.11, 0.12), Color(0.03, 0.07, 0.24), Color(0.36, 0.02, 0.02), Color(0.36, 0.28, 0.20)]

var city: City
var g: RoadGraph
var player: PlayerCar
var cars: Array[NpcCar] = []
var density := 1.0
var target := 60
var busy_crossings := {}        # edge -> pedestrians on its crossings
var _grid := {}
var _t := 0.0
var _spawn_t := 0.0
var _tick := 0
var _plate := 0
var room := 5.0                 # lane kilometres nearby, weighted by importance
var _room_t := -1.0
signal honked(at: Vector3)


func setup(c: City, p: PlayerCar) -> void:
	city = c
	g = c.graph
	player = p


func clear() -> void:
	for c in cars:
		c.queue_free()
	cars.clear()


func _physics_process(dt: float) -> void:
	if city == null or player == null:
		return
	_tick += 1
	if _tick % 2:
		return
	dt *= 2.0
	_t += dt
	_index()
	_spawn_t -= dt
	if _spawn_t <= 0.0:
		_spawn_t = 0.10
		_population()
	var night := city.sky.night > 0.35 or city.sky.rain_now > 0.3
	var o := player.global_position
	for i in range(cars.size() - 1, -1, -1):
		var c := cars[i]
		var d := c.global_position.distance_to(o)
		if d > GONE:
			c.queue_free()
			cars.remove_at(i)
			continue
		if c.parked:
			c.lamps(dt, night, _t)
			continue
		c.think -= dt
		if c.think <= 0.0:
			c.think = 0.09 if d < NEAR else 0.2
			_think(c, d)
		_move(c, dt)
		c.apply(dt, d < NEAR)
		c.lamps(dt, night, _t + c.length)
		c.collision_layer = 8 if d < 60.0 else 0


func _index() -> void:
	_grid.clear()
	for c in cars:
		var k := Vector2i(floori(c.global_position.x / 24.0), floori(c.global_position.z / 24.0))
		if _grid.has(k):
			_grid[k].append(c)
		else:
			_grid[k] = [c]


func near(p: Vector3, r: float) -> Array[NpcCar]:
	var out: Array[NpcCar] = []
	for z in range(floori((p.z - r) / 24.0), floori((p.z + r) / 24.0) + 1):
		for x in range(floori((p.x - r) / 24.0), floori((p.x + r) / 24.0) + 1):
			for c: Variant in _grid.get(Vector2i(x, z), []):
				if is_instance_valid(c):
					out.append(c)
	return out


# ---------------------------------------------------------------- population
func _population() -> void:
	if _t > _room_t:
		_room_t = _t + 2.0
		_measure()
	target = int(minf(78.0, room * 13.0) * density * Settings.traffic)
	if cars.size() >= target:
		return
	var o := player.global_position
	var ahead := player.linear_velocity * 5.0
	var c := o + ahead * 0.5
	var tries := 6
	while tries > 0:
		tries -= 1
		var a := randf() * TAU
		var r := randf_range(SPAWN_IN, SPAWN_OUT) if _t > 3.0 else randf_range(25.0, SPAWN_OUT)
		var p := c + Vector3(cos(a), 0, sin(a)) * r
		p.y = o.y
		var es := g.edges_near(p, 20.0)
		if es.is_empty():
			continue
		var e := es[randi() % es.size()]
		var f := g.flags(e)
		if f & RoadGraph.INTERNAL or not f & RoadGraph.MAIN or g.length(e) < 25.0 or g.cls(e) >= RoadGraph.SERVICE:
			continue
		var cl := g.cls(e)
		var want: float = [1.0, 1.0, 1.0, 0.9, 0.7, 0.35, 0.16, 0.05][cl]
		if randf() > want:
			continue
		var w := e * 2
		if not f & RoadGraph.ONEWAY and randf() < 0.5:
			w += 1
		var n := g.lanes(w)
		if n < 1:
			continue
		var k := randi() % n
		var s := randf_range(g.trim_start(w) + 6.0, maxf(g.stop_line(w) - 8.0, g.trim_start(w) + 7.0))
		if s > g.length(e):
			continue
		var q := g.lane_point(w, k, s)
		if q.distance_to(o) < (45.0 if _t < 3.0 else 85.0) or absf(q.y - o.y) > 25.0:
			continue
		if not _free(q, 11.0):
			continue
		_add_car(w, k, s, cl)
		return


## Lane kilometres within reach, so quiet districts stay quiet.
func _measure() -> void:
	var o := player.global_position
	room = 0.0
	for e in g.edges_near(o, SPAWN_OUT):
		if not g.flags(e) & RoadGraph.MAIN or g.flags(e) & RoadGraph.INTERNAL:
			continue
		var c := g.cls(e)
		if g.point(e, g.length(e) * 0.5).distance_squared_to(o) < SPAWN_OUT * SPAWN_OUT:
			room += g.length(e) * (g.lanes(e * 2) + g.lanes(e * 2 + 1)) / 1000.0 * [1.0, 1.2, 1.2, 1.1, 0.8, 0.35, 0.16, 0.05, 0.0][c]


func _free(q: Vector3, r: float) -> bool:
	for x in near(q, r + 6.0):
		if x.global_position.distance_to(q) < r + x.half:
			return false
	return true


func _add_car(w: int, k: int, s: float, cl: int) -> NpcCar:
	var id := "compact"
	var r := randf()
	for m: Array in MIX:
		r -= m[1]
		if r <= 0.0:
			id = m[0]
			break
	if id == "bus" and cl > RoadGraph.TERTIARY or id == "truck" and cl > RoadGraph.UNCLASSIFIED:
		id = "kei"
	var c := NpcCar.new()
	var taxi := id in ["jpntaxi", "comfort"]
	var livery := "pearl"
	var tint: Color = PAINT[randi() % PAINT.size()]
	if taxi:
		var l: Array = Catalog.CARS[id].livery
		livery = l[randi() % l.size()]
		tint = Color(0, 0, 0, 0)
	elif id == "bus":
		tint = Color(0.10, 0.36, 0.20) if randf() < 0.6 else Color(0.55, 0.12, 0.10)
	elif id in ["truck", "hiace", "keitruck"] and randf() < 0.75:
		tint = Color(0.82, 0.82, 0.81)
	_plate += 1
	var plate := _plate % 16
	if not taxi and id not in ["bus", "truck"]:
		plate = 28 + _plate % 4 if id in ["kei", "keitruck"] else 16 + _plate % 12
	c.setup(id, livery, tint, plate)
	c.taxi = taxi
	add_child(c)
	if taxi or id in ["crown"] and false:
		c.model.set_sign([0, 0, 1, 1, 2, 3][randi() % 6])
		c.model.set_andon(true)
	elif c.model.andon_mesh:      # private sedans and vans have no roof lamp
		c.model.andon_mesh.visible = false
	c.desire = randf_range(0.86, 1.12)
	c.path = LanePath.new(g)
	c.path.add_way(w, k, s)
	c.s = 0.0
	c.v = g.speed(w >> 1) / 3.6 * 0.6
	_extend(c)
	c.apply(0.016, true)
	cars.append(c)
	return c


func _extend(c: NpcCar) -> void:
	var guard := 0
	while c.path.total() - c.s < 70.0 and guard < 8:
		guard += 1
		var w := c.path.way
		var opts := LanePath.exits(g, w)
		var best := -1
		var bt := 0
		var score := -1.0
		var mask := (g.moves(w) >> (4 * mini(c.path.lane, 7))) & 15
		for x in opts:
			var f := g.flags(x >> 1)
			if not f & RoadGraph.MAIN or g.lanes(x) < 1:
				continue
			var t := g.turn(w, x)
			var ok := t == RoadGraph.STRAIGHT and mask & 2 or t == RoadGraph.LEFT and mask & 1 or t == RoadGraph.RIGHT and mask & 4
			var sc := randf() * (3.0 if t == RoadGraph.STRAIGHT else 1.0) * (1.0 if ok or mask == 0 else 0.02)
			sc *= [1.0, 1.0, 1.0, 1.0, 0.8, 0.35, 0.12, 0.03, 0.01][g.cls(x >> 1)]
			if t == RoadGraph.UTURN:
				sc *= 0.01
			if sc > score:
				score = sc
				best = x
				bt = t
		if best < 0:
			c.path.way = w
			break
		var n := g.lanes(best)
		var k := mini(c.path.lane, n - 1)
		if bt == RoadGraph.LEFT:
			k = 0
		elif bt == RoadGraph.RIGHT:
			k = n - 1
		c.path.connect_to(best, k, bt)


# ------------------------------------------------------------------ decisions
func _think(c: NpcCar, _d: float) -> void:
	var tr := c.path.trim(c.s)
	c.s -= tr
	_extend(c)
	var room := c.path.total() - c.s
	c.stop_at = 999.0
	c.turn = 0
	if room < 14.0:             # nowhere to go: leave the map quietly
		c.stop_at = room - c.half
	# --- signals, stop signs, priority
	for m in c.path.marks:
		var to: float = m.s - c.s - c.half
		if m.leave < c.s:
			continue
		if to > 60.0:
			break
		if to < 38.0:
			c.turn = m.turn
		var j := g.exit_junction(m.way)
		var ctl := g.control(m.way)
		var brake_d := c.v * c.v / 5.6
		if to > -1.2:
			if ctl == 1 and j >= 0:
				var st := Signals.state(j, g.group(m.way))
				var go: bool = st == Signals.GREEN or st == Signals.ARROW and m.turn == RoadGraph.RIGHT or st == Signals.YELLOW and to < brake_d
				if not go:
					c.stop_at = minf(c.stop_at, to - 0.5)
			elif ctl == 2:
				if not c.passed.has(m.way):
					c.stop_at = minf(c.stop_at, to - 0.3)
					if c.v < 0.3 and to < 2.5:
						c.hold += 0.12
						if c.hold > 0.8 and _clear(c, m) or c.hold > 14.0:
							c.passed[m.way] = true
							c.hold = 0.0
			elif g.cls(m.way >> 1) > RoadGraph.TERTIARY and to < 14.0 and not _clear(c, m):
				c.stop_at = minf(c.stop_at, to - 0.3)
			if ctl != 1 and busy_crossings.get(m.way >> 1, 0) > 0 and to > brake_d * 0.8 - 1.0 and c.wait < 25.0:
				c.stop_at = minf(c.stop_at, to - 0.5)
		elif c.passed.size() > 6:
			c.passed.clear()
		# inside the junction: give way before crossing oncoming traffic or people
		if c.s < m.leave and to < 12.0:
			var mid: float = lerpf(m.enter, m.leave, 0.42) - c.s - c.half
			if m.turn == RoadGraph.RIGHT and mid > -1.0 and _oncoming(c, m) and c.wait < 25.0:
				var arrow := ctl == 1 and Signals.state(j, g.group(m.way)) != Signals.GREEN
				if not arrow:
					c.stop_at = minf(c.stop_at, mid)
			if m.turn != RoadGraph.STRAIGHT and busy_crossings.get(m.next >> 1, 0) > 0:
				var out: float = m.leave - c.s - c.half - 1.5
				if out > -1.0 and c.wait < 20.0:
					c.stop_at = minf(c.stop_at, out)
		break
	# --- vehicles ahead on the same path
	c.target_gap = 999.0
	c.gap_v = 0.0
	c.push -= 0.1
	if c.wait > 9.0 and c.stop_at > 1.5 and c.push < -3.0:
		c.push = 5.0
	var reach := clampf(c.v * 3.2 + 10.0, 12.0, 60.0)
	var pos := c.global_position
	var f := c.fwd
	for x in near(pos, reach):
		if x == c:
			continue
		_obstacle(c, pos, f, reach, x.global_position, x.fwd, x.half, x.width, x.v, x.parked)
	var pf := player.forward()
	_obstacle(c, pos, f, reach, player.global_position, pf, player.spec.length * 0.5, player.spec.width, player.speed, false)
	if c.target_gap < 5.0 and c.v < 0.3 and c.global_position.distance_to(player.global_position) < 14.0 and c.stop_at > 20.0:
		c.honk += 0.1
		if c.honk > 5.0 and player.blinker != 2:
			c.honk = -8.0
			honked.emit(c.global_position)


func _obstacle(c: NpcCar, pos: Vector3, f: Vector3, reach: float, q: Vector3, qf: Vector3, qh: float, qw: float, qv: float, _parked: bool) -> void:
	var r := q - pos
	if absf(r.y) > 3.0:
		return
	var along := r.dot(f)
	if along < -1.0 or along > reach:
		return
	if c.push > 0.0 and f.dot(qf) < 0.75 and q != player.global_position:
		return
	# two right-turners facing each other pass left to left
	if f.dot(qf) < -0.35 and c.turn == RoadGraph.RIGHT and absf(r.dot(RoadGraph.left_of(f))) > 1.2:
		return
	# compare with the path rather than the heading so that curves work
	var need := (c.width + qw) * 0.5 + 0.25
	var cr := absf(f.dot(qf))
	need = lerpf(qh + c.width * 0.5, need, cr * cr)
	var d := c.path.at(c.s + along) - q
	d.y = 0.0
	var step := 0.0
	if d.length() > need:
		d = c.path.at(c.s + along * 1.12 + 1.0) - q
		d.y = 0.0
		if d.length() > need:
			return
		step = 1.0
	var gap := along - c.half - lerpf(qw * 0.5, qh, cr) + step
	# somebody turning across in front with a later claim does not block the leader
	if gap < c.target_gap and gap > -c.half:
		c.target_gap = gap
		c.gap_v = maxf(qv * f.dot(qf), 0.0)


## No conflicting traffic near or inside the junction.
func _clear(c: NpcCar, m: Dictionary) -> bool:
	var p := c.path.at((m.enter + m.leave) * 0.5)
	var mine := g.cls(m.way >> 1)
	for x in near(p, 32.0):
		if x == c or x.parked:
			continue
		var r := p - x.global_position
		if absf(r.y) > 3.0 or absf(x.fwd.dot(c.fwd)) > 0.8:
			continue
		var d := r.length()
		var closing := r.dot(x.fwd)
		if d < 7.0 or closing > 0.0 and closing / maxf(x.v, 0.5) < 3.4 and x.v > 1.0 and g.cls(maxi(x.path.way_at(x.s), 0) >> 1) <= mine:
			return false
	var pr := p - player.global_position
	if absf(player.forward().dot(c.fwd)) < 0.8 and pr.length() < 34.0 and pr.dot(player.forward()) > -4.0 and pr.length() / maxf(player.speed, 0.4) < 4.0:
		return false
	return true


func _oncoming(c: NpcCar, m: Dictionary) -> bool:
	var p := c.path.at((m.enter + m.leave) * 0.5)
	for x in near(p, 48.0):
		if x == c or x.turn == RoadGraph.RIGHT or x.v < 1.5 and x.stop_at < 50.0:
			continue
		var r := p - x.global_position
		if absf(r.y) < 3.0 and x.fwd.dot(c.path.dir(m.enter)) < -0.75:
			var a := r.dot(x.fwd)
			if a > -3.0 and a < maxf(x.v * 3.6, 9.0):
				return true
	if player.forward().dot(c.path.dir(m.enter)) < -0.75 and player.blinker != 1:
		var a := (p - player.global_position).dot(player.forward())
		if a > -3.0 and a < maxf(player.speed * 3.6, 7.0) and player.speed > 1.0:
			return true
	return false


# ------------------------------------------------------------------- motion
func _move(c: NpcCar, dt: float) -> void:
	var lim := c.path.limit(c.s) * c.desire
	# slow down for bends: compare headings a little further on
	var look := clampf(c.v * 1.4, 5.0, 22.0)
	var ang := c.path.dir(c.s).angle_to(c.path.dir(c.s + look))
	if ang > 0.08:
		var rad := look / ang
		lim = minf(lim, sqrt(2.1 * rad))
	var a_max := 1.5
	var b := 2.2
	var free := 1.0 - pow(c.v / maxf(lim, 0.5), 4.0)
	var acc := a_max * maxf(free, -2.0)
	var gap := c.target_gap
	var dv := c.v - c.gap_v
	if gap < 200.0:
		var want := 2.4 + maxf(0.0, c.v * 1.25 + c.v * dv / (2.0 * sqrt(a_max * b)))
		acc = minf(acc, a_max * (free - pow(want / maxf(gap, 0.3), 2.0)))
	if c.stop_at < 200.0:
		var want := 0.6 + maxf(0.0, c.v * 0.7 + c.v * c.v / (2.0 * sqrt(a_max * b)))
		acc = minf(acc, a_max * (free - pow(want / maxf(c.stop_at, 0.25), 2.0)))
		if c.stop_at < 0.4:
			acc = minf(acc, -3.0)
	acc = clampf(acc, -7.5, a_max)
	c.acc = lerpf(c.acc, acc, 1.0 - exp(-dt * 7.0)) if acc > -4.0 else acc
	c.v = maxf(c.v + c.acc * dt, 0.0)
	if c.v < 0.05 and acc < 0.05:
		c.v = 0.0
	c.braking = c.acc < -0.5 or c.v < 0.1
	c.wait = c.wait + dt if c.v < 0.3 else 0.0
	var ds := c.v * dt
	c.s += ds
	c.target_gap -= ds - c.gap_v * dt
	c.stop_at -= ds
