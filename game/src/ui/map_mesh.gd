class_name MapMesh
extends RefCounted
## 2D meshes of a region for the navigation screens, built once on a worker thread.

const GROUPS := [[RoadGraph.RESIDENTIAL, RoadGraph.LIVING, RoadGraph.SERVICE], [RoadGraph.TERTIARY, RoadGraph.UNCLASSIFIED],
	[RoadGraph.PRIMARY, RoadGraph.SECONDARY, RoadGraph.TRUNK], [RoadGraph.MOTORWAY]]
static var _cache := {}


static func of(city: City) -> Dictionary:
	if not _cache.has(city.region):
		_cache[city.region] = build(city)
	return _cache[city.region]


static func _mesh(v: PackedVector2Array, uv: PackedVector2Array, ix: PackedInt32Array) -> ArrayMesh:
	var a := []
	a.resize(Mesh.ARRAY_MAX)
	a[Mesh.ARRAY_VERTEX] = v
	if uv.size():
		a[Mesh.ARRAY_TEX_UV] = uv
	a[Mesh.ARRAY_INDEX] = ix
	var m := ArrayMesh.new()
	if v.size():
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a)
	return m


## Quads along a polyline; a short overlap hides the joints.
static func strip(p: PackedVector2Array) -> ArrayMesh:
	var v := PackedVector2Array()
	var uv := PackedVector2Array()
	var ix := PackedInt32Array()
	for i in p.size() - 1:
		_seg(p[i], p[i + 1], v, uv, ix)
	return _mesh(v, uv, ix)


static func _seg(a: Vector2, b: Vector2, v: PackedVector2Array, uv: PackedVector2Array, ix: PackedInt32Array) -> void:
	var d := (b - a).normalized()
	var n := Vector2(-d.y, d.x)
	var o := v.size()
	v.append(a); v.append(a); v.append(b); v.append(b)
	uv.append(n - d * 0.5); uv.append(-n - d * 0.5); uv.append(-n + d * 0.5); uv.append(n + d * 0.5)
	ix.append(o); ix.append(o + 1); ix.append(o + 2)
	ix.append(o); ix.append(o + 2); ix.append(o + 3)


static func build(city: City) -> Dictionary:
	var g := city.graph
	var out := {}
	var bg := city.pack.block("mapbg")
	for n in ["water", "grass"]:
		if bg.has(n + "_v"):
			out[n] = _mesh(bg[n + "_v"], PackedVector2Array(), bg[n + "_i"])
	var grp := PackedInt32Array()
	grp.resize(16)
	for i in GROUPS.size():
		for c: int in GROUPS[i]:
			grp[c] = i
	var vs: Array[PackedVector2Array] = []
	var us: Array[PackedVector2Array] = []
	var xs: Array[PackedInt32Array] = []
	for _i in GROUPS.size():
		vs.append(PackedVector2Array())
		us.append(PackedVector2Array())
		xs.append(PackedInt32Array())
	for k in GROUPS.size():
		var v := vs[k]
		var u := us[k]
		var x := xs[k]
		for e in g.count:
			if grp[g.cls(e)] != k:
				continue
			var o := g.ei[e * RoadGraph.EI + RoadGraph.OFF]
			var a := g.pt[o]
			for i in range(o + 1, o + g.ei[e * RoadGraph.EI + RoadGraph.NPT]):
				var b := g.pt[i]
				if k > 1 or i == o + g.ei[e * RoadGraph.EI + RoadGraph.NPT] - 1 or a.distance_squared_to(b) > 60.0:
					_seg(Vector2(a.x, a.z), Vector2(b.x, b.z), v, u, x)
					a = b
		out["road%d" % k] = _mesh(v, u, x)
	return out
