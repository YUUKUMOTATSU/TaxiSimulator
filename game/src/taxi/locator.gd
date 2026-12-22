class_name Locator
extends RefCounted
## Where the car is on the road network.

var g: RoadGraph
var e := -1
var way := -1                   # directed by the heading of the car
var s := 0.0                    # along the way
var off := 0.0                  # metres left of the centre line, seen in driving direction
var dist := 999.0               # from the centre line
var align := 1.0                # heading against the way, 1 = parallel
var limit := 40.0
var on_road := false
var changed := false            # way changed with this update


func _init(graph: RoadGraph) -> void:
	g = graph


func update(p: Vector3, f: Vector3) -> void:
	changed = false
	var r := g.nearest(p, 26.0)
	if r.is_empty():
		on_road = false
		return
	# prefer the current road while it is still plausible, so junctions do not flicker
	var w: int = r.e * 2
	if g.way_dir(w, r.s).dot(f) < 0.0:
		w += 1
	var was := way
	e = r.e
	way = w
	s = r.s if w & 1 == 0 else g.length(e) - float(r.s)
	off = r.d if w & 1 == 0 else -float(r.d)
	dist = r.dist
	align = g.way_dir(way, s).dot(f)
	on_road = dist < g.width(e) * 0.5 + 1.5
	if not g.internal(e):
		limit = g.speed(e)
	changed = was != way


func road() -> String:
	return g.road_name(e) if e >= 0 else ""


func expressway() -> bool:
	return e >= 0 and g.cls(e) == RoadGraph.MOTORWAY


## Way and position of an entry of the map's point lists ({e, s, f}).
static func way_of(d: Dictionary) -> int:
	return int(d.e) * 2 + (0 if int(d.f) else 1)


static func s_of(g_: RoadGraph, d: Dictionary) -> float:
	return float(d.s) if int(d.f) else g_.length(int(d.e)) - float(d.s)
