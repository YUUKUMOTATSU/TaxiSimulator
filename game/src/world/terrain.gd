class_name Terrain
extends RefCounted
## Same piecewise linear ground as tools/mapgen/geo.py.

var x0: float
var z0: float
var cell: float
var gx: int
var gz: int
var h: PackedFloat32Array


func _init(meta: Dictionary, b: Dictionary) -> void:
	x0 = meta.x0
	z0 = meta.z0
	cell = meta.cell
	gx = int(meta.gx)
	gz = int(meta.gz)
	h = b.h


func height(x: float, z: float) -> float:
	var u := clampf((x - x0) / cell, 0.0, gx - 1.0001)
	var v := clampf((z - z0) / cell, 0.0, gz - 1.0001)
	var i := int(u)
	var j := int(v)
	u -= i
	v -= j
	var k := j * gx + i
	var a := h[k]
	var d := h[k + gx + 1]
	if u > v:
		var b := h[k + 1]
		return a + (b - a) * u + (d - b) * v
	var c := h[k + gx]
	return a + (d - c) * u + (c - a) * v
