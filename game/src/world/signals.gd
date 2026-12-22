class_name Signals
extends RefCounted
## Traffic light timing. The same formula runs in signal.gdshader.

enum {GREEN, YELLOW, RED, ARROW}
const YEL := 3.0
const CLEAR := 2.5
static var time := 0.0
static var graph: RoadGraph:
	set(g):
		graph = g
		_prepare()
const CYCLE := 100.0
static var _plan: PackedVector4Array      # two groups per junction


## Every signal shares one cycle. The lights of a street turn green together, so traffic
## moves in platoons as it does under area control; side roads get the short phase.
static func _prepare() -> void:
	_plan = PackedVector4Array()
	if graph == null:
		return
	var n := graph.ji.size() / 2
	_plan.resize(n * 2)
	for j in n:
		var best := [99, 99]
		var road := ["", ""]
		for w: int in graph.jways.get(j, []):
			var k := clampi(graph.group(w), 0, 1)
			var c := graph.cls(w >> 1)
			if c < best[k]:
				best[k] = c
				road[k] = graph.road_name(w >> 1)
		var main := 0 if best[0] <= best[1] else 1
		var r := absi(hash(j * 7919 + 13))
		var even: bool = graph.ji[j * 2 + 1] == 1 and absi(best[0] - best[1]) <= 1
		var a := 7.0 if graph.ji[j * 2 + 1] == 1 else 0.0
		var one := YEL + a + CLEAR
		var free := CYCLE - one * 2.0
		var g := free * (0.54 if even else 0.0) + (0.0 if even else free - 22.0 - float(r % 4))
		var name: String = road[main]
		var off := float(absi(hash(name)) % 100) if name else float((r >> 9) % 100)
		off += float((r >> 4) % 7) - 3.0
		_plan[j * 2 + main] = Vector4(off, g, a, CYCLE)
		_plan[j * 2 + 1 - main] = Vector4(off + g + one, free - g, a, CYCLE)


## Own offset, green, right-turn arrow time and cycle of one approach group.
static func plan(j: int, group: int) -> Vector4:
	return _plan[j * 2 + clampi(group, 0, 1)]


static func state(j: int, group: int) -> int:
	var p := plan(j, group)
	var t := fposmod(time - p.x, p.w)
	if t < p.y: return GREEN
	if t < p.y + YEL: return YELLOW
	if t < p.y + YEL + p.z: return ARROW
	return RED


## Seconds until this group turns green (0 while green).
static func wait(j: int, group: int) -> float:
	var p := plan(j, group)
	var t := fposmod(time - p.x, p.w)
	return 0.0 if t < p.y else p.w - t


## Seconds of green left (0 when not green).
static func remain(j: int, group: int) -> float:
	var p := plan(j, group)
	return maxf(p.y - fposmod(time - p.x, p.w), 0.0)


## Pedestrians walk together with the vehicle group of the same direction.
static func can_walk(j: int, group: int) -> bool:
	var p := plan(j, group)
	return fposmod(time - p.x, p.w) < p.y - 9.0
