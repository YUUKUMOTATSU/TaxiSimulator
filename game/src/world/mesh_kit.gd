class_name MeshKit
extends RefCounted
## Small geometry builder. Colours carry material data for prop.gdshader.

var v := PackedVector3Array()
var n := PackedVector3Array()
var uv := PackedVector2Array()
var uv2 := PackedVector2Array()
var col := PackedColorArray()
var idx := PackedInt32Array()
var surf := Vector2(0.6, 0.0)       # roughness, metallic


func tri(a: Vector3, b: Vector3, c: Vector3, nn: Vector3, color: Color, ua := Vector2.ZERO, ub := Vector2.ZERO, uc := Vector2.ZERO) -> void:
	var o := v.size()
	v.append_array([a, b, c])
	n.append_array([nn, nn, nn])
	uv.append_array([ua, ub, uc])
	uv2.append_array([surf, surf, surf])
	col.append_array([color, color, color])
	idx.append_array([o, o + 1, o + 2])


## Corners clockwise as seen from the front; a is top left in texture space.
func quad(a: Vector3, b: Vector3, c: Vector3, d: Vector3, color: Color, r := Rect2(0, 0, 1, 1)) -> void:
	var nn := (c - a).cross(b - a).normalized()
	var o := v.size()
	v.append_array([a, b, c, d])
	n.append_array([nn, nn, nn, nn])
	uv.append_array([r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)])
	uv2.append_array([surf, surf, surf, surf])
	col.append_array([color, color, color, color])
	idx.append_array([o, o + 1, o + 2, o, o + 2, o + 3])


func box(c: Vector3, half: Vector3, color: Color, b := Basis.IDENTITY) -> void:
	for k in 6:
		var ax := k >> 1
		var sg := 1.0 if k & 1 else -1.0
		var e := Vector3.ZERO
		e[ax] = half[ax] * sg
		var u := Vector3.ZERO
		var w := Vector3.ZERO
		if ax == 1:
			u.x = half.x
			w.z = -half.z * sg
		elif ax == 0:
			u.z = -half.z * sg
			w.y = half.y
		else:
			u.x = half.x * sg
			w.y = half.y
		quad(c + b * (e - u + w), c + b * (e + u + w), c + b * (e + u - w), c + b * (e - u - w), color)


func tube(a: Vector3, b: Vector3, r0: float, r1: float, color: Color, seg := 8, cap := false) -> void:
	var d := (b - a).normalized()
	var s := d.cross(Vector3.RIGHT if absf(d.x) < 0.9 else Vector3.UP).normalized()
	var t := d.cross(s)
	var o := v.size()
	for i in seg + 1:
		var an := TAU * i / seg
		var nn := s * cos(an) + t * sin(an)
		v.append_array([a + nn * r0, b + nn * r1])
		n.append_array([nn, nn])
		uv.append_array([Vector2(float(i) / seg, 0), Vector2(float(i) / seg, 1)])
		uv2.append_array([surf, surf])
		col.append_array([color, color])
		if i < seg:
			var k := o + i * 2
			idx.append_array([k, k + 1, k + 2, k + 2, k + 1, k + 3])
	if cap:
		for i in seg:
			var p := s * cos(TAU * i / seg) + t * sin(TAU * i / seg)
			var q := s * cos(TAU * (i + 1) / seg) + t * sin(TAU * (i + 1) / seg)
			tri(b, b + q * r1, b + p * r1, d, color)


func arrays() -> Array:
	var a := []
	a.resize(Mesh.ARRAY_MAX)
	a[Mesh.ARRAY_VERTEX] = v
	a[Mesh.ARRAY_NORMAL] = n
	a[Mesh.ARRAY_TEX_UV] = uv
	a[Mesh.ARRAY_TEX_UV2] = uv2
	a[Mesh.ARRAY_COLOR] = col
	a[Mesh.ARRAY_INDEX] = idx
	return a


func commit(mat: Material, into: ArrayMesh = null) -> ArrayMesh:
	var m := into if into else ArrayMesh.new()
	if not v.is_empty():
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays())
		m.surface_set_material(m.get_surface_count() - 1, mat)
	return m
