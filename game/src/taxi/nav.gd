class_name Nav
extends RefCounted
## Route guidance. Searches run on a worker thread.

var g: RoadGraph
var active := false
var target_way := -1
var target_s := 0.0
var target := Vector3.ZERO
var label := ""
var ways := PackedInt32Array()
var length := 0.0               # of the whole route when it was found
var left := 0.0                 # metres still to go
var line := PackedVector2Array()
var next_turn := RoadGraph.STRAIGHT
var next_dist := 0.0
var next_name := ""
var avoid_toll := true
var failed := false
var _idx := 0
var _task := -1
var _res := {}
var _off := 0.0
var _rest := PackedFloat32Array()   # length from the start of each way to the target
signal found


func _init(graph: RoadGraph) -> void:
	g = graph


func set_target(way: int, s: float, name: String) -> void:
	target_way = way
	target_s = s
	target = g.way_point(way, s) + RoadGraph.left_of(g.way_dir(way, s)) * (g.kerb(way) - 1.2)
	label = name
	active = true
	failed = false
	ways = PackedInt32Array()
	line = PackedVector2Array()
	length = 0.0
	left = 0.0
	_off = 99.0


func clear() -> void:
	active = false
	ways = PackedInt32Array()
	line = PackedVector2Array()


func wait() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func _search(from: int, s0: float, to: int, s1: float, toll: bool) -> void:
	var r := g.route(from, s0, to, s1, toll)
	if r.is_empty() and toll:
		r = g.route(from, s0, to, s1, false)
	r.to = to
	r.s1 = s1
	_res = r


func update(loc: Locator, dt: float) -> void:
	if not active or loc.way < 0:
		return
	if _task >= 0:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		if _res.get("to", -1) == target_way and _res.get("s1", -1.0) == target_s:
			_take(loc)
		return
	var i := _find(loc.way)
	if i >= 0:
		_idx = i
		_off = 0.0
		left = maxf(_rest[i] - loc.s, 0.0)
		_instruct(loc)
	elif not g.internal(loc.e if loc.e >= 0 else 0) or ways.is_empty():
		_off += dt
		if _off > 1.5 and loc.on_road:
			_off = 0.0
			_task = WorkerThreadPool.add_task(_search.bind(loc.way, loc.s, target_way, target_s, avoid_toll))


func _find(w: int) -> int:
	for i in range(_idx, mini(_idx + 14, ways.size())):
		if ways[i] == w:
			return i
	return ways.find(w)


func _take(loc: Locator) -> void:
	if not _res.has("ways"):
		failed = true
		_off = -8.0
		return
	failed = false
	ways = _res.ways
	_idx = 0
	_rest.resize(ways.size())
	var rest := target_s
	for i in range(ways.size() - 1, -1, -1):
		if i < ways.size() - 1:
			rest += g.length(ways[i] >> 1)
		_rest[i] = rest
	left = maxf(_rest[0] - loc.s, 0.0)
	if length == 0.0:
		length = left
	line = PackedVector2Array()
	for i in ways.size():
		var w := ways[i]
		var l := g.length(w >> 1)
		var a := loc.s if i == 0 else 0.0
		var b := target_s if i == ways.size() - 1 else l
		var n := maxi(1, int((b - a) / 14.0))
		for k in n:
			var q := g.way_point(w, lerpf(a, b, float(k) / n))
			line.append(Vector2(q.x, q.z))
	line.append(Vector2(target.x, target.z))
	found.emit()


func _instruct(loc: Locator) -> void:
	var d := g.length(loc.way >> 1) - loc.s
	next_turn = RoadGraph.STRAIGHT
	next_dist = left
	next_name = label
	var from := loc.way
	for i in range(_idx + 1, ways.size()):
		var w := ways[i]
		if g.internal(w >> 1):
			d += g.length(w >> 1)
			continue
		var t := g.turn(from, w)
		if t != RoadGraph.STRAIGHT:
			next_turn = t
			next_dist = d
			next_name = g.road_name(w >> 1)
			return
		from = w
		d += g.length(w >> 1)
		if d > 3000.0:
			return
