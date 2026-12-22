class_name People
extends Node3D
## Pedestrians on the pavements and crossings around the player.

enum {WALK, GOTO, WAIT, CROSS}
const NEAR := 42.0
const FAR := 135.0

class Walker:
	var fig: Figure
	var way := 0                # walking direction along the edge
	var side := 1.0             # + on the left of the way
	var s := 0.0
	var v := 1.3
	var state := WALK
	var goal := Vector3.ZERO
	var next := Vector2i(-1, 0) # way, side after GOTO
	var cross := 0.0            # position of the crossing on the way
	var wait := 0.0
	var startled := 0.0
	var hold := 0.0             # letting a car go first

var city: City
var g: RoadGraph
var traffic: Traffic
var player: PlayerCar
var walkers: Array[Walker] = []
var amount := 1.0
var place := 0.5
var _t := 0.0
var _tick := 0
var _place_t := 0.0
signal struck(speed: float)


func setup(c: City, t: Traffic, p: PlayerCar) -> void:
	city = c
	g = c.graph
	traffic = t
	player = p


func clear() -> void:
	for w in walkers:
		w.fig.queue_free()
	walkers.clear()


## How busy the streets are at an hour of the day, 0..1.
static func bustle(hour: float) -> float:
	var h: Array[float] = [0.30, 0.18, 0.10, 0.07, 0.08, 0.20, 0.42, 0.80, 1.0, 0.75, 0.70, 0.80, 1.0, 0.88, 0.80, 0.82, 0.88, 1.0, 1.0, 0.95, 0.85, 0.75, 0.62, 0.45]
	var i := int(hour) % 24
	return lerpf(h[i], h[(i + 1) % 24], hour - floorf(hour))


static func side_point(gr: RoadGraph, way: int, side: float, s: float) -> Vector3:
	var e := way >> 1
	var sw := gr.sidewalk(e)
	var o := gr.kerb(way) + sw * 0.55 if sw > 0.5 else gr.kerb(way) - 0.35
	return gr.way_point(way, s) + RoadGraph.left_of(gr.way_dir(way, s)) * o * side + Vector3(0, 0.15 if sw > 0.5 else 0.0, 0)


func _physics_process(dt: float) -> void:
	if city == null or player == null:
		return
	_tick += 1
	if _tick % 2:
		return
	dt *= 2.0
	_t += dt
	_place_t -= dt
	if _place_t <= 0.0:
		_place_t = 2.0
		_measure()
	if _tick % 8 == 0:
		_spawn()
	traffic.busy_crossings.clear()
	var o := player.global_position
	for i in range(walkers.size() - 1, -1, -1):
		var w := walkers[i]
		var d := w.fig.position.distance_to(o)
		if d > FAR:
			w.fig.queue_free()
			walkers.remove_at(i)
			continue
		if d > 60.0 and (i + _tick / 2) % 3:
			if w.state == CROSS:
				_mark(w)
			continue
		w.hold -= dt
		if w.hold > 0.0:
			w.fig.set_pose(w.fig.phase, move_toward(w.fig.stride, 0.0, dt * 4.0))
		else:
			_step(w, dt * (3.0 if d > 60.0 else 1.0))
		if d < 16.0:
			_near_player(w)


## Busy places are where many destinations are.
func _measure() -> void:
	var n := 0.0
	var o := player.global_position
	for d: Dictionary in city.meta.dest:
		var w: float = {"station": 3.0, "shop": 1.6, "sight": 1.6, "night": 1.5, "food": 1.0, "office": 1.2, "event": 1.5}.get(d.k, 0.3)
		if not d.has("p"):
			d.p = g.point(int(d.e), float(d.s))
		if (d.p as Vector3).distance_squared_to(o) < 350.0 * 350.0:
			n += w
	place = clampf(0.16 + n * 0.055, 0.16, 1.0)


func _spawn() -> void:
	var rainy := lerpf(1.0, 0.55, city.sky.rain_now)
	var want := int(95.0 * amount * place * bustle(city.sky.hour) * rainy) + 4
	if walkers.size() >= want:
		return
	var o := player.global_position
	for _i in 4:
		var a := randf() * TAU
		var r := randf_range(NEAR if _t > 2.0 else 8.0, FAR - 15.0)
		var p := o + Vector3(cos(a), 0, sin(a)) * r
		var es := g.edges_near(p, 12.0)
		if es.is_empty():
			continue
		var e := es[randi() % es.size()]
		var c := g.cls(e)
		if c == RoadGraph.MOTORWAY or g.flags(e) & (RoadGraph.DECK | RoadGraph.INTERNAL | RoadGraph.LINK) or g.length(e) < 16.0:
			continue
		if g.sidewalk(e) < 0.5 and randf() > 0.3:
			continue
		var w := Walker.new()
		w.way = e * 2 + randi() % 2
		w.side = 1.0 if randf() < 0.5 else -1.0
		w.s = randf_range(g.trim_start(w.way) + 1.0, g.length(e) - g.trim_end(w.way) - 2.0)
		if w.s < 0.5 or w.s > g.length(e):
			continue
		var q := side_point(g, w.way, w.side, w.s)
		if q.distance_to(o) < (NEAR if _t > 2.0 else 5.0) or absf(q.y - o.y) > 14.0:
			continue
		w.v = randf_range(1.1, 1.65)
		w.fig = Figure.new().make()
		w.fig.position = q
		w.fig.face(g.way_dir(w.way, w.s))
		w.fig.set_pose(randf() * TAU, 0.4)
		add_child(w.fig)
		walkers.append(w)


func _step(w: Walker, dt: float) -> void:
	w.startled = maxf(w.startled - dt, 0.0)
	match w.state:
		WALK:
			w.s += w.v * dt
			var stop := g.length(w.way >> 1) - g.trim_end(w.way) - 0.8
			if w.s >= stop:
				w.s = maxf(stop, 0.0)
				_corner(w)
				return
			w.fig.walk_to(side_point(g, w.way, w.side, w.s), dt, w.v * 1.15)
		GOTO:
			if w.fig.walk_to(w.goal, dt, w.v):
				if w.next.x >= 0:
					w.way = w.next.x
					w.side = w.next.y
					w.s = g.trim_start(w.way) + 0.5
					w.state = WALK
				else:
					w.state = WAIT
					w.wait = 0.0
		WAIT:
			w.wait += dt
			var q := side_point(g, w.way, -w.side, w.cross)
			w.fig.face(q - w.fig.position, 0.15)
			w.fig.set_pose(w.fig.phase, move_toward(w.fig.stride, 0.0, dt * 3.0))
			var j := g.exit_junction(w.way)
			var ok := false
			if g.control(w.way) == 1 and j >= 0:
				ok = Signals.can_walk(j, 1 - g.group(w.way))
			else:
				if w.wait > 1.2:
					_mark(w)      # drivers have to give way
				ok = w.wait > 0.8 and _road_clear(w)
			if ok or w.wait > 90.0:
				w.state = CROSS
				w.goal = q
		CROSS:
			_mark(w)
			var hurry := 1.0
			var j := g.exit_junction(w.way)
			if g.control(w.way) == 1 and j >= 0 and not Signals.can_walk(j, 1 - g.group(w.way)):
				hurry = 1.7
			if w.fig.walk_to(w.goal, dt, w.v * hurry):
				w.side = -w.side
				w.s = w.cross
				if randf() < 0.5:         # carry on round the corner, else walk away from the junction
					w.way ^= 1
					w.side = -w.side
					w.s = g.length(w.way >> 1) - w.cross
				w.state = WALK
				if w.way & 1 == 0 and w.s >= g.length(w.way >> 1) - g.trim_end(w.way) - 0.8:
					_corner(w, false)


func _mark(w: Walker) -> void:
	var e := w.way >> 1
	traffic.busy_crossings[e] = traffic.busy_crossings.get(e, 0) + 1


func _corner(w: Walker, may_cross := true) -> void:
	var stop := g.length(w.way >> 1) - g.trim_end(w.way)
	if may_cross and randf() < 0.5:
		for c in g.crossings(w.way):
			if c > stop - 14.0:
				w.cross = c
				w.goal = side_point(g, w.way, w.side, c)
				w.next = Vector2i(-1, 0)
				w.state = GOTO
				return
	var best := 15.0
	var pick := Vector2i(-1, 0)
	for x in LanePath.exits(g, w.way):
		if g.cls(x >> 1) == RoadGraph.MOTORWAY or g.deck(x >> 1) or g.length(x >> 1) < 8.0:
			continue
		for sd in [1, -1]:
			var q := side_point(g, x, sd, minf(g.trim_start(x) + 0.5, g.length(x >> 1)))
			var d := q.distance_to(w.fig.position)
			if d < best:
				best = d
				pick = Vector2i(x, sd)
				w.goal = q
	if pick.x >= 0:
		w.next = pick
		w.state = GOTO
	else:
		w.way ^= 1
		w.side = -w.side
		w.s = g.length(w.way >> 1) - w.s
		w.state = WALK


func _road_clear(w: Walker) -> bool:
	var c := g.way_point(w.way, w.cross)
	for x in traffic.near(c, 30.0):
		var r := c - x.global_position
		var a := r.dot(x.fwd)
		if a > 0.0 and a < x.v * 2.6 + 3.0 + x.half and x.v > 1.2 and absf(r.dot(RoadGraph.left_of(x.fwd))) < 6.0:
			return false
	var r := c - player.global_position
	var a := r.dot(player.forward())
	return not (a > 0.0 and a < player.speed * 2.4 + 4.0 and player.speed > 1.5 and r.length() < 40.0)


## Steps out of the way of the car, and notices when that was not enough.
func _near_player(w: Walker) -> void:
	var r := w.fig.position - player.global_position
	if absf(r.y) > 2.5:
		return
	var f := player.forward()
	var a := r.dot(f) * signf(player.speed + 0.001)
	var l := r.dot(RoadGraph.left_of(f))
	var hw: float = player.spec.width * 0.5
	var hl: float = player.spec.length * 0.5
	var sp := absf(player.speed)
	# off the marked crossings people wait until the car has gone by
	if sp > 1.0 and w.state in [WALK, GOTO] and a > 0.0 and a < hl + sp * 1.3 and absf(l) > hw + 0.3 and absf(l) < hw + 1.6:
		w.hold = 0.25
	if sp > 1.0 and a > 0.0 and a < hl + sp * 0.9 and absf(l) < hw + 0.5:
		w.fig.position += RoadGraph.left_of(f) * signf(l + 0.001) * 0.055
	if absf(a) < hl + 0.15 and absf(l) < hw + 0.12 and w.startled <= 0.0:
		if sp > 2.2:
			w.startled = 6.0
			struck.emit(sp)
		w.fig.position += RoadGraph.left_of(f) * signf(l + 0.001) * (hw + 0.35 - absf(l))


## Somebody on (or about to step onto) a crossing just ahead of the car.
func ahead_on_crossing(p: Vector3, f: Vector3, reach: float) -> bool:
	for w in walkers:
		if w.state != CROSS:
			continue
		var r := w.fig.position - p
		var a := r.dot(f)
		if a > 0.0 and a < reach and absf(r.dot(RoadGraph.left_of(f))) < 3.2 and absf(r.y) < 2.5:
			return true
	return false
