class_name RoadGraph
extends RefCounted
## Drivable network. A "way" is a directed edge: edge * 2, plus 1 when it is
## travelled from b to a. Offsets are positive to the left of travel.

const LANE_W := 3.1
const CELL := 64.0
enum {MOTORWAY, TRUNK, PRIMARY, SECONDARY, TERTIARY, UNCLASSIFIED, RESIDENTIAL, LIVING, SERVICE}
enum {ONEWAY = 1, LINK = 2, INTERNAL = 4, SIDEWALK = 8, YELLOW = 16, DECK = 32, MAIN = 64, FLAT = 128}
# columns of ei / ef
enum {A, B, CLS, FLAGS, LF, LB, SPEED, NAME, CA, CB, STOP_A, STOP_B, GA, GB, MV_A, MV_B, OFF, NPT}
enum {W, SW, TA, TB, SA, SB, GAP, LEN}
enum {STRAIGHT = 0, LEFT = -1, RIGHT = 1, UTURN = 2}
const EI := 18
const EF := 8

var count := 0
var node: PackedVector3Array
var ei: PackedInt32Array
var ef: PackedFloat32Array
var pt: PackedVector3Array
var cum: PackedFloat32Array           # distance along the edge at each point
var xw: PackedFloat32Array
var xo: PackedInt32Array
var ji: PackedInt32Array              # signal, big
var jf: PackedFloat32Array            # x, z, r
var names: PackedStringArray
var _out_o: PackedInt32Array          # ways leaving each node, CSR
var _out: PackedInt32Array
var _grid := {}
var jways := {}                       # junction -> ways that enter it


func _init(b: Dictionary) -> void:
	node = b.node
	ei = b.ei
	ef = b.ef
	pt = b.pt
	xw = b.get("xw", PackedFloat32Array())
	xo = b.xo
	ji = b.ji
	jf = b.jf
	names = (b.names as PackedByteArray).get_string_from_utf8().split("\n")
	count = ei.size() / EI
	cum.resize(pt.size())
	var deg := PackedInt32Array()
	deg.resize(node.size() + 1)
	for e in count:
		var o := ei[e * EI + OFF]
		var n := ei[e * EI + NPT]
		var s := 0.0
		cum[o] = 0.0
		for k in range(o + 1, o + n):
			var d := pt[k] - pt[k - 1]
			s += Vector2(d.x, d.z).length()
			cum[k] = s
		ef[e * EF + LEN] = s
		deg[ei[e * EI + A] + 1] += 1
		if not ei[e * EI + FLAGS] & ONEWAY:
			deg[ei[e * EI + B] + 1] += 1
		_grid_add(e, o, n)
		for way: int in ([e * 2] if ei[e * EI + FLAGS] & ONEWAY else [e * 2, e * 2 + 1]):
			var j := exit_junction(way)
			if j >= 0 and not ei[e * EI + FLAGS] & INTERNAL:
				if not jways.has(j):
					jways[j] = PackedInt32Array()
				jways[j].append(way)
	for i in range(1, deg.size()):
		deg[i] += deg[i - 1]
	_out_o = deg.duplicate()
	_out.resize(deg[-1])
	var fill := deg.duplicate()
	for e in count:
		var a := ei[e * EI + A]
		_out[fill[a]] = e * 2
		fill[a] += 1
		if not ei[e * EI + FLAGS] & ONEWAY:
			var c := ei[e * EI + B]
			_out[fill[c]] = e * 2 + 1
			fill[c] += 1


func _grid_add(e: int, o: int, n: int) -> void:
	var last := Vector2i(1 << 30, 0)
	for k in range(o, o + n - 1):
		var p := pt[k]
		var q := pt[k + 1]
		var steps := maxi(1, int(ceil((q - p).length() / 24.0)))
		for t in steps + 1:
			var r := p.lerp(q, float(t) / steps)
			var c := Vector2i(floori(r.x / CELL), floori(r.z / CELL))
			if c != last:
				last = c
				var l: PackedInt32Array = _grid.get(c, PackedInt32Array())
				if l.is_empty() or l[-1] != e:
					l.append(e)
					_grid[c] = l


# --------------------------------------------------------------- properties
func flags(e: int) -> int: return ei[e * EI + FLAGS]
func cls(e: int) -> int: return ei[e * EI + CLS]
func length(e: int) -> float: return ef[e * EF + LEN]
func width(e: int) -> float: return ef[e * EF + W]
func sidewalk(e: int) -> float: return ef[e * EF + SW]
func speed(e: int) -> float: return float(ei[e * EI + SPEED])
func road_name(e: int) -> String: return names[ei[e * EI + NAME]]
func oneway(e: int) -> bool: return ei[e * EI + FLAGS] & ONEWAY != 0
func deck(e: int) -> bool: return ei[e * EI + FLAGS] & DECK != 0
func internal(e: int) -> bool: return ei[e * EI + FLAGS] & INTERNAL != 0
func lanes(way: int) -> int: return ei[(way >> 1) * EI + LF + (way & 1)]
func end_node(way: int) -> int: return ei[(way >> 1) * EI + B - (way & 1)]
func start_node(way: int) -> int: return ei[(way >> 1) * EI + A + (way & 1)]
func exit_junction(way: int) -> int: return ei[(way >> 1) * EI + CB - (way & 1)]
func entry_junction(way: int) -> int: return ei[(way >> 1) * EI + CA + (way & 1)]
## 0 none, 1 signal, 2 stop sign at the end of the way
func control(way: int) -> int: return ei[(way >> 1) * EI + STOP_B - (way & 1)]
func group(way: int) -> int: return ei[(way >> 1) * EI + GB - (way & 1)]
func moves(way: int) -> int: return ei[(way >> 1) * EI + MV_B - (way & 1)]


## Distance along the way (from its own start) of the stop line.
func stop_line(way: int) -> float:
	var e := way >> 1
	return ef[e * EF + SB] if way & 1 == 0 else ef[e * EF + LEN] - ef[e * EF + SA]


func trim_start(way: int) -> float: return ef[(way >> 1) * EF + TA + (way & 1)]
func trim_end(way: int) -> float: return ef[(way >> 1) * EF + TB - (way & 1)]


func ways_from(n: int) -> PackedInt32Array:
	return _out.slice(_out_o[n], _out_o[n + 1])


## Crossings along a way, as distances from its start.
func crossings(way: int) -> PackedFloat32Array:
	var e := way >> 1
	var r := xw.slice(xo[e], xo[e + 1])
	if way & 1:
		for i in r.size():
			r[i] = ef[e * EF + LEN] - r[i]
	return r


# ----------------------------------------------------------------- geometry
func _seg(e: int, s: float) -> int:
	var o := ei[e * EI + OFF]
	var hi := o + ei[e * EI + NPT] - 1
	var lo := o
	while hi - lo > 1:
		var m := (lo + hi) >> 1
		if cum[m] <= s:
			lo = m
		else:
			hi = m
	return lo


func point(e: int, s: float) -> Vector3:
	var k := _seg(e, s)
	var d := cum[k + 1] - cum[k]
	return pt[k].lerp(pt[k + 1], clampf((s - cum[k]) / maxf(d, 0.001), 0.0, 1.0))


func way_point(way: int, s: float) -> Vector3:
	return point(way >> 1, s if way & 1 == 0 else ef[(way >> 1) * EF + LEN] - s)


## Horizontal unit direction of travel.
func way_dir(way: int, s: float) -> Vector3:
	var e := way >> 1
	var k := _seg(e, s if way & 1 == 0 else ef[e * EF + LEN] - s)
	var d := pt[k + 1] - pt[k]
	d.y = 0.0
	return (d if way & 1 == 0 else -d).normalized()


static func left_of(d: Vector3) -> Vector3:
	return Vector3(d.z, 0.0, -d.x)


## Lateral position of lane k (0 = leftmost), positive to the left of the centre line.
func lane_offset(way: int, k: int) -> float:
	var e := way >> 1
	var f := ei[e * EI + FLAGS]
	var lf := ei[e * EI + LF]
	var lb := ei[e * EI + LB]
	if f & ONEWAY:
		return lf * LANE_W * 0.5 - LANE_W * (k + 0.5)
	if lf + lb > 2:
		return (lf + lb) * LANE_W * 0.5 - LANE_W * (k + 0.5)
	var w := ef[e * EF + W]
	return maxf(w * 0.5 - 1.25, 0.0) if w < 5.6 else minf(w * 0.25, 1.65)


func lane_point(way: int, k: int, s: float) -> Vector3:
	return way_point(way, s) + left_of(way_dir(way, s)) * lane_offset(way, k)


## Offset of the left kerb from the centre line.
func kerb(way: int) -> float: return ef[(way >> 1) * EF + W] * 0.5


# ------------------------------------------------------------------ queries
func edges_near(p: Vector3, reach: float) -> PackedInt32Array:
	var out := PackedInt32Array()
	var seen := {}
	for z in range(floori((p.z - reach) / CELL), floori((p.z + reach) / CELL) + 1):
		for x in range(floori((p.x - reach) / CELL), floori((p.x + reach) / CELL) + 1):
			for e: int in _grid.get(Vector2i(x, z), PackedInt32Array()):
				if not seen.has(e):
					seen[e] = true
					out.append(e)
	return out


## Closest edge: {e, s, d (signed, + left of a->b), dist, y}; empty if none.
## Height differences count so that decks and the street below stay apart.
func nearest(p: Vector3, reach := 40.0, need := 0, avoid := 0) -> Dictionary:
	var best := reach
	var r := {}
	for e in edges_near(p, reach):
		var f := ei[e * EI + FLAGS]
		if f & need != need or f & avoid:
			continue
		var o := ei[e * EI + OFF]
		for k in range(o, o + ei[e * EI + NPT] - 1):
			var a := pt[k]
			var b := pt[k + 1]
			var dx := b.x - a.x
			var dz := b.z - a.z
			var l2 := dx * dx + dz * dz
			if l2 < 1e-6:
				continue
			var t := clampf(((p.x - a.x) * dx + (p.z - a.z) * dz) / l2, 0.0, 1.0)
			var qx := p.x - a.x - dx * t
			var qz := p.z - a.z - dz * t
			var y := a.y + (b.y - a.y) * t
			var dist := sqrt(qx * qx + qz * qz) + maxf(absf(p.y - y) - 1.5, 0.0) * 3.0
			if dist < best:
				best = dist
				var l := sqrt(l2)
				r = {"e": e, "s": cum[k] + l * t, "d": (qx * dz - qz * dx) / l, "dist": dist, "y": y}
	return r


## Ways that can be reached from a start way and also lead back to it on ordinary roads.
## Pockets cut off by the edge of the map or by one-way streets are left out.
func core(start: int) -> PackedByteArray:
	var n := ei.size() / EI * 2
	var from := PackedInt32Array()
	var to := PackedInt32Array()
	for w in n:
		var e := w >> 1
		if ei[e * EI + CLS] == MOTORWAY or w & 1 and oneway(e):
			continue
		var q := end_node(w)
		var many := _out_o[q + 1] - _out_o[q] > 1
		for k in range(_out_o[q], _out_o[q + 1]):
			var x := _out[k]
			if x == (w ^ 1) and many or ei[(x >> 1) * EI + CLS] == MOTORWAY:
				continue
			from.append(w)
			to.append(x)
	var out := PackedByteArray()
	out.resize(n)
	for dir in 2:
		var a := from if dir == 0 else to
		var b := to if dir == 0 else from
		var o := PackedInt32Array()
		o.resize(n + 2)
		for x in a:
			o[x + 2] += 1
		for i in range(2, n + 2):
			o[i] += o[i - 1]
		var list := PackedInt32Array()
		list.resize(b.size())
		for i in b.size():
			list[o[a[i] + 1]] = b[i]
			o[a[i] + 1] += 1
		var bit := 1 << dir
		var stack := PackedInt32Array([start])
		out[start] |= bit
		while stack.size():
			var w := stack[-1]
			stack.resize(stack.size() - 1)
			for k in range(o[w], o[w + 1]):
				var x := list[k]
				if not out[x] & bit:
					out[x] |= bit
					stack.append(x)
	return out


## Turn made from the end of one way into another.
func turn(way: int, next: int) -> int:
	if next == (way ^ 1):
		return UTURN
	var a := way_dir(way, maxf(length(way >> 1) - trim_end(way) - 1.0, 0.0))
	var b := way_dir(next, minf(trim_start(next) + 1.0, length(next >> 1)))
	var ang := a.signed_angle_to(b, Vector3.UP)       # + is to the left
	if absf(ang) < deg_to_rad(38):
		return STRAIGHT
	if absf(ang) > deg_to_rad(158):
		return UTURN
	return LEFT if ang > 0.0 else RIGHT


# ------------------------------------------------------------------ routing
## Fastest path between positions on two ways. Returns {ways, length, time} or {}.
## Call from a worker thread for long trips.
func route(from: int, s0: float, to: int, s1: float, avoid_toll := true, shortest := false) -> Dictionary:
	if from == to and s1 > s0:
		return {"ways": PackedInt32Array([from]), "length": s1 - s0, "time": (s1 - s0) / 8.0}
	var goal := way_point(to, s1)
	var cost := {from: 0.0}
	var prev := {}
	var heap: Array[Vector2] = [Vector2(0, from)]
	var done := {}
	var vmax := 12.0 if avoid_toll else 18.0
	while not heap.is_empty():
		var top := _pop(heap)
		var w := int(top.y)
		if done.has(w):
			continue
		done[w] = true
		if w == to and prev.has(w):
			break
		var n := end_node(w)
		var base: float = cost[w]
		for k in range(_out_o[n], _out_o[n + 1]):
			var x := _out[k]
			if done.has(x) and x != from or x == (w ^ 1) and _out_o[n + 1] - _out_o[n] > 1:
				continue
			var e := x >> 1
			var c := ei[e * EI + CLS]
			if avoid_toll and c == MOTORWAY:
				continue
			var v := speed(e) / 3.6 * (0.62 if c > MOTORWAY else 0.95)
			if c >= RESIDENTIAL:
				v *= 0.7
			var dc := length(e) / (9.0 if shortest else v)
			if x == to:
				dc *= clampf(s1 / maxf(length(e), 1.0), 0.0, 1.0)
			var t := turn(w, x)
			if t == RIGHT:
				dc += 9.0
			elif t == LEFT:
				dc += 4.0
			elif t == UTURN:
				dc += 80.0
			# two right turns across a median are a U-turn as well
			if internal(w >> 1) and prev.has(w) and not internal(e) and turn(prev[w], x) == UTURN:
				dc += 80.0
			if control(w) == 1:
				dc += 9.0
			var g := base + dc
			if x == to and x == from or g < cost.get(x, INF):
				cost[x] = g
				prev[x] = w
				var p := node[end_node(x)]
				_push(heap, Vector2(g + Vector2(p.x - goal.x, p.z - goal.z).length() / vmax, x))
	if not prev.has(to):
		return {}
	var out := PackedInt32Array([to])
	var w := to
	while prev.has(w):
		w = prev[w]
		out.append(w)
		if w == from:
			break
	out.reverse()
	var total := -s0 + s1
	for i in out.size() - 1:
		total += length(out[i] >> 1)
	return {"ways": out, "length": total, "time": cost[to]}


static func _push(h: Array[Vector2], v: Vector2) -> void:
	h.append(v)
	var i := h.size() - 1
	while i > 0:
		var p := (i - 1) >> 1
		if h[p].x <= v.x:
			break
		h[i] = h[p]
		i = p
	h[i] = v


static func _pop(h: Array[Vector2]) -> Vector2:
	var top := h[0]
	var v: Vector2 = h.pop_back()
	var n := h.size()
	if n == 0:
		return top
	var i := 0
	while true:
		var c := i * 2 + 1
		if c >= n:
			break
		if c + 1 < n and h[c + 1].x < h[c].x:
			c += 1
		if h[c].x >= v.x:
			break
		h[i] = h[c]
		i = c
	h[i] = v
	return top
