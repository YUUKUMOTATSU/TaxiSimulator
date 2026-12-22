class_name LanePath
extends RefCounted
## Polyline that a vehicle follows, extended way by way. Marks remember where
## stop lines, junction entries and way changes lie along it.

var g: RoadGraph
var pts := PackedVector3Array()
var cum := PackedFloat32Array()
var way := -1                   # last way appended
var lane := 0
var marks: Array[Dictionary] = []   # {s, way, next, turn, enter, leave}
var spans: Array[Vector3] = []  # start distance, speed limit, way
var _k := 0
static var _exits := {}


func _init(graph: RoadGraph) -> void:
	g = graph


func total() -> float:
	return cum[-1] if cum.size() else 0.0


func _add(p: Vector3) -> void:
	if pts.is_empty():
		pts.append(p)
		cum.append(0.0)
		return
	var d := pts[-1].distance_to(p)
	if d > 0.05:
		pts.append(p)
		cum.append(cum[-1] + d)


## Straight part of a way from s0 to its junction, on lane k.
## With k0 the car starts on that lane and moves over to k once it is under way.
func add_way(w: int, k: int, s0 := -1.0, k0 := -1) -> void:
	way = w
	lane = k
	var e := w >> 1
	var a := maxf(g.trim_start(w), 0.0) if s0 < 0.0 else s0
	var b := maxf(g.length(e) - g.trim_end(w), a + 0.5)
	spans.append(Vector3(total(), g.speed(e) / 3.6, w))
	var o := g.lane_offset(w, k)
	var o0 := g.lane_offset(w, k0) if k0 >= 0 else o
	var over := clampf((b - a) * 0.6, 8.0, 45.0)
	var n := maxi(1, int(ceil((b - a) / 7.0)))
	for i in n + 1:
		var s := lerpf(a, b, float(i) / n)
		_add(g.way_point(w, s) + RoadGraph.left_of(g.way_dir(w, s)) * lerpf(o0, o, smoothstep(4.0, 4.0 + over, s - a)))


## Ways reachable from the end of w, looking through junction interiors.
static func exits(graph: RoadGraph, w: int) -> PackedInt32Array:
	if _exits.has(w):
		return _exits[w]
	var out := PackedInt32Array()
	var stack: Array[Vector2i] = [Vector2i(w, 0)]
	var seen := {w: true}
	while stack.size():
		var t: Vector2i = stack.pop_back()
		for x in graph.ways_from(graph.end_node(t.x)):
			if seen.has(x) or x == (t.x ^ 1) or x == (w ^ 1):
				continue
			seen[x] = true
			if graph.internal(x >> 1):
				if t.y < 4:
					stack.append(Vector2i(x, t.y + 1))
			else:
				out.append(x)
	_exits[w] = out
	return out


## Joins the current end to lane k of way x with a smooth curve.
func connect_to(x: int, k: int, turn: int, k_end := -1) -> void:
	var a := pts[-1]
	var e := way >> 1
	var da := g.way_dir(way, g.length(e) - g.trim_end(way) - 0.2)
	var sb := minf(g.trim_start(x), g.length(x >> 1) * 0.9)
	var db := g.way_dir(x, sb + 0.2)
	var b := g.way_point(x, sb) + RoadGraph.left_of(db) * g.lane_offset(x, k)
	var d := a.distance_to(b)
	var line := g.stop_line(way) - (g.length(e) - g.trim_end(way))   # <= 0, before the junction edge
	var m := {"s": total() + minf(line, 0.0), "way": way, "next": x, "turn": turn, "enter": total(), "leave": 0.0}
	var n := maxi(2, int(ceil(d / 2.5)))
	var c0 := a + da * d * (0.42 if turn == RoadGraph.STRAIGHT else 0.52)
	var c1 := b - db * d * (0.42 if turn == RoadGraph.STRAIGHT else 0.52)
	for i in range(1, n + 1):
		_add(a.bezier_interpolate(c0, c1, b, float(i) / n))
	m.leave = total()
	marks.append(m)
	add_way(x, k if k_end < 0 else k_end, sb, k)


## Drops geometry that is already behind; returns the distance removed.
func trim(s: float) -> float:
	var k := 0
	while k + 2 < cum.size() and cum[k + 1] < s - 12.0:
		k += 1
	if k < 12:
		return 0.0
	var d := cum[k]
	pts = pts.slice(k)
	cum = cum.slice(k)
	for i in cum.size():
		cum[i] -= d
	for i in range(marks.size() - 1, -1, -1):
		marks[i].s -= d
		marks[i].enter -= d
		marks[i].leave -= d
		if marks[i].leave < -20.0:
			marks.remove_at(i)
	for i in range(spans.size()):
		spans[i].x -= d
	while spans.size() > 1 and spans[1].x < -15.0:
		spans.remove_at(0)
	_k = 0
	return d


func _seek(s: float) -> int:
	if _k >= cum.size() - 1 or cum[_k] > s:
		_k = 0
	while _k < cum.size() - 2 and cum[_k + 1] < s:
		_k += 1
	return _k


func at(s: float) -> Vector3:
	var k := _seek(s)
	return pts[k].lerp(pts[k + 1], clampf((s - cum[k]) / maxf(cum[k + 1] - cum[k], 0.01), 0.0, 1.0))


func dir(s: float) -> Vector3:
	var k := _seek(s)
	return pts[k].direction_to(pts[k + 1])


func limit(s: float) -> float:
	var v := 8.0
	for q in spans:
		if q.x > s + 1.0:
			break
		v = q.y
	return v


func way_at(s: float) -> int:
	var w := int(spans[0].z) if spans.size() else -1
	for q in spans:
		if q.x > s + 0.5:
			break
		w = int(q.z)
	return w
