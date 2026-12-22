class_name TileBuilder
extends RefCounted
## Turns one packed tile into nodes. Runs on worker threads: it only touches the
## arrays it creates and the read-only resources in Mats and Props.

const TILE := 256.0
const LANE_W := 3.1
const DEEP := 1.6          # how far walls continue below the entrance level
enum {HOUSE, APARTMENT, ZAKKYO, OFFICE, TOWER, INDUSTRIAL, PUBLIC, TEMPLE, PODIUM}

var terrain: Terrain
var origin: Vector3
var d: Dictionary


func _init(p_terrain: Terrain, p_origin: Vector3, data: Dictionary) -> void:
	terrain = p_terrain
	origin = p_origin
	d = data


static func _mesh_node(m: Mesh, name: String, shadow := true) -> MeshInstance3D:
	var n := MeshInstance3D.new()
	n.name = name
	n.mesh = m
	n.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if shadow else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return n


## Ground, buildings and elevated roads: everything visible from far away.
func base() -> Node3D:
	var root := Node3D.new()
	root.position = origin
	var gm := ArrayMesh.new()
	for l: Array in [["land", 2], ["grass", 3], ["dirt", 4], ["ballast", 5], ["road", 0], ["walk", 1], ["white", 6], ["yellow", 7]]:
		_flat(gm, l[0], Mats.ground[l[1]])
	_flat(gm, "water", Mats.water)
	if gm.get_surface_count():
		root.add_child(_mesh_node(gm, "ground", false))
	var bm := _buildings()
	if bm:
		root.add_child(_mesh_node(bm, "buildings"))
	var k := MeshKit.new()
	k.surf = Vector2(0.88, 0.0)
	var road := MeshKit.new()
	var walk := MeshKit.new()
	var white := MeshKit.new()
	_decks(k, road, walk, white)
	_piers(k)
	_rails(k)
	_quay(k)
	var dm := ArrayMesh.new()
	road.commit(Mats.ground[0], dm)
	walk.commit(Mats.ground[1], dm)
	white.commit(Mats.ground[6], dm)
	k.commit(Mats.prop, dm)
	if dm.get_surface_count():
		root.add_child(_mesh_node(dm, "decks"))
	return root


## Street furniture, signs, signals and collision for the tiles around the player.
func detail() -> Node3D:
	var root := Node3D.new()
	root.position = origin
	var k := MeshKit.new()
	k.surf = Vector2(0.8, 0.0)
	_curbs(k)
	_roof_gear(k)
	var m := k.commit(Mats.prop)
	if m.get_surface_count():
		root.add_child(_mesh_node(m, "fittings"))
	_instances(root)
	_signal_heads(root)
	_wires(root)
	_collision(root)
	return root


# ------------------------------------------------------------------ surfaces
func _flat(m: ArrayMesh, name: String, mat: Material) -> void:
	if not d.has(name + "_i"):
		return
	var a := []
	a.resize(Mesh.ARRAY_MAX)
	a[Mesh.ARRAY_VERTEX] = d[name + "_v"]
	a[Mesh.ARRAY_INDEX] = d[name + "_i"]
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a)
	m.surface_set_material(m.get_surface_count() - 1, mat)


func _curbs(k: MeshKit) -> void:
	var c: PackedFloat32Array = d.get("curb", PackedFloat32Array())
	var col := Color(0.36, 0.355, 0.34)
	for i in range(0, c.size(), 6):
		var a := Vector3(c[i], c[i + 1], c[i + 2])
		var b := Vector3(c[i + 3], c[i + 4], c[i + 5])
		# solid side is on the left of a->b, so the face looks right
		var u := Vector3(0, 0.152, 0)
		k.quad(a + u, b + u, b - Vector3(0, 0.03, 0), a - Vector3(0, 0.03, 0), col)
		var e := b - a
		var l := Vector3(e.z, 0, -e.x).normalized() * 0.15
		k.quad(a + u + l, b + u + l, b + u, a + u, col * 1.08)


func _quay(k: MeshKit) -> void:
	var c: PackedFloat32Array = d.get("quay", PackedFloat32Array())
	var col := Color(0.30, 0.295, 0.28)
	for i in range(0, c.size(), 6):
		var a := Vector3(c[i], c[i + 1], c[i + 2])
		var b := Vector3(c[i + 3], c[i + 4], c[i + 5])
		k.quad(a + Vector3(0, 0.3, 0), b + Vector3(0, 0.3, 0), b - Vector3(0, 4.4, 0), a - Vector3(0, 4.4, 0), col)
		var e := b - a
		var l := Vector3(e.z, 0, -e.x).normalized() * 0.35
		k.quad(a + Vector3(0, 0.3, 0) + l, b + Vector3(0, 0.3, 0) + l, b + Vector3(0, 0.3, 0), a + Vector3(0, 0.3, 0), col * 1.1)
		k.quad(b + Vector3(0, 0.3, 0) + l, a + Vector3(0, 0.3, 0) + l, a - Vector3(0, 0.1, 0) + l, b - Vector3(0, 0.1, 0) + l, col)
		var g := l * 0.5 + Vector3(0, 0.3, 0)
		var white := Color(0.55, 0.57, 0.56)
		for y: float in [0.45, 0.8]:
			k.box((a + b) * 0.5 + g + Vector3(0, y, 0), Vector3(e.length() * 0.5, 0.02, 0.02), white, _along(e))


static func _along(e: Vector3) -> Basis:
	var f := e.normalized()
	var s := f.cross(Vector3.UP).normalized()
	return Basis(f, s.cross(f), s)


# ----------------------------------------------------------------- buildings
func _buildings() -> ArrayMesh:
	if not d.has("b_head"):
		return null
	var h: PackedInt32Array = d.b_head
	var p: PackedFloat32Array = d.b_pts
	var t: PackedInt32Array = d.b_tri
	var nb := h.size() / 11
	# count first, then fill plain arrays: much faster than appending
	var walls := 0
	var rv := 0
	var ri := 0
	for i in nb:
		var o := i * 11
		if h[o + 7] == 0:
			walls += h[o + 6] * 2
			rv += h[o + 6]
			ri += h[o + 9]
		else:
			walls += 6
			rv += 16
			ri += 24
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var uv := PackedVector2Array()
	var uv2 := PackedVector2Array()
	var cu := PackedByteArray()
	var ix := PackedInt32Array()
	v.resize(walls * 4)
	n.resize(walls * 4)
	uv.resize(walls * 4)
	uv2.resize(walls * 4)
	cu.resize(walls * 16)
	ix.resize(walls * 6)
	var Rv := PackedVector3Array()
	var Rn := PackedVector3Array()
	var Ru := PackedVector2Array()
	var Rc := PackedByteArray()
	var Ri := PackedInt32Array()
	Rv.resize(rv)
	Rn.resize(rv)
	Ru.resize(rv)
	Rc.resize(rv * 4)
	Ri.resize(ri)
	var w := 0
	var r := 0
	var rk := 0
	var po := 0
	var to := 0
	for i in nb:
		var o := i * 11
		var style := h[o]
		var seed := h[o + 1]
		var bh := h[o + 2] * 0.01
		var minh := h[o + 3] * 0.01
		var by := h[o + 4] * 0.01
		var floors := h[o + 5]
		var np := h[o + 6]
		var kind := h[o + 7]
		var front := h[o + 8]
		var nt := h[o + 9]
		var fl := (2 if h[o + 10] else 0) | (4 if minh > 0.5 else 0)
		var lo := by + minh - (DEEP if minh < 0.5 else 0.0)
		var y0 := by + minh
		var hw := bh - minh
		var pitched := kind != 0
		var rise := 0.0
		if pitched:
			var a0 := Vector2(p[po], p[po + 1])
			var a1 := Vector2(p[po + 2], p[po + 3])
			var a2 := Vector2(p[po + 4], p[po + 5])
			rise = minf(minf(a0.distance_to(a1), a1.distance_to(a2)) * 0.25, hw * 0.4)
			hw -= rise
		var top := y0 + hw
		for e in np:
			var ia := po + e * 2
			var ib := po + ((e + 1) % np) * 2
			var ax := p[ia]
			var az := p[ia + 1]
			var bx := p[ib]
			var bz := p[ib + 1]
			var dx := bx - ax
			var dz := bz - az
			var ln := sqrt(dx * dx + dz * dz)
			var nn := Vector3(dz, 0, -dx) / maxf(ln, 0.01)
			var c := w * 4
			v[c] = Vector3(bx, top, bz)
			v[c + 1] = Vector3(ax, top, az)
			v[c + 2] = Vector3(ax, lo, az)
			v[c + 3] = Vector3(bx, lo, bz)
			uv[c] = Vector2(0, hw)
			uv[c + 1] = Vector2(ln, hw)
			uv[c + 2] = Vector2(ln, lo - y0)
			uv[c + 3] = Vector2(0, lo - y0)
			_wall(w, c, nn, ln, hw, style, seed, floors, fl | (1 if e == front else 0), n, uv2, cu, ix)
			w += 1
			if not pitched:
				# inside of the parapet
				c = w * 4
				v[c] = Vector3(ax, top, az)
				v[c + 1] = Vector3(bx, top, bz)
				v[c + 2] = Vector3(bx, top - 0.95, bz)
				v[c + 3] = Vector3(ax, top - 0.95, az)
				for q in 4:
					uv[c + q] = Vector2(0.1, hw - 0.02)
				_wall(w, c, -nn, 0.5, hw, style, seed, floors, fl, n, uv2, cu, ix)
				w += 1
		if not pitched:
			for e in np:
				Rv[r + e] = Vector3(p[po + e * 2], top - 0.9, p[po + e * 2 + 1])
				Rn[r + e] = Vector3.UP
				Ru[r + e] = Vector2(p[po + e * 2], p[po + e * 2 + 1])
				Rc.encode_u32((r + e) * 4, style | seed << 8 | mini(floors, 255) << 16)
			for e in nt:
				Ri[rk + e] = t[to + e] + r
			r += np
			rk += nt
		else:
			var q: Array[Vector3] = []
			for e in 4:
				q.append(Vector3(p[po + e * 2], top, p[po + e * 2 + 1]))
			if q[0].distance_to(q[1]) < q[1].distance_to(q[2]):
				q = [q[1], q[2], q[3], q[0]]
			var L := (q[1] - q[0]).normalized()
			var S := (q[3] - q[0]).normalized()
			var half := q[0].distance_to(q[3]) * 0.5
			var up := Vector3(0, rise, 0)
			var inset := minf(half * 0.9, q[0].distance_to(q[1]) * 0.5 - 0.2) if kind == 2 else -0.35
			var m0 := (q[0] + q[3]) * 0.5 + L * inset + up
			var m1 := (q[1] + q[2]) * 0.5 - L * inset + up
			var ov := 0.5
			var drop := Vector3(0, -rise / half * ov, 0)
			var el := ov if kind == 2 else 0.35
			var e0 := q[0] - S * ov - L * el + drop
			var e1 := q[1] - S * ov + L * el + drop
			var e2 := q[2] + S * ov + L * el + drop
			var e3 := q[3] + S * ov - L * el + drop
			var sl := sqrt(half * half + rise * rise)
			for f: Array in [[e0, e1, m1, m0], [e2, e3, m0, m1], [e1, e2, m1, m1], [e3, e0, m0, m0]]:
				var a: Vector3 = f[0]
				var b: Vector3 = f[1]
				var c2: Vector3 = f[2]
				var d2: Vector3 = f[3]
				var nn := (b - a).cross(d2 - a)
				if nn.length_squared() < 1e-4:
					nn = (b - a).cross(c2 - a)
				nn = nn.normalized()
				if nn.y < 0.0:
					nn = -nn
				var gable_end: bool = kind == 1 and c2 == d2
				if gable_end:
					# closes the gable with plain wall, sits flush with the facade
					var s := 1.0 if a == e1 else -1.0
					a = q[1] if s > 0 else q[3]
					b = q[2] if s > 0 else q[0]
					c2 = (a + b) * 0.5 + up
					d2 = c2
					nn = L * s
				Rv[r] = a
				Rv[r + 1] = b
				Rv[r + 2] = c2
				Rv[r + 3] = d2
				var wd := a.distance_to(b)
				Ru[r] = Vector2(0, 0)
				Ru[r + 1] = Vector2(wd, 0)
				Ru[r + 2] = Vector2(wd * 0.5, sl)
				Ru[r + 3] = Vector2(wd * 0.5, sl)
				if c2 != d2:
					Ru[r + 2] = Vector2(wd, sl)
					Ru[r + 3] = Vector2(0, sl)
				for e in 4:
					Rn[r + e] = nn
					Rc.encode_u32((r + e) * 4, style | seed << 8 | mini(floors, 255) << 16 | (4 if gable_end else 8) << 24)
				Ri[rk] = r
				Ri[rk + 1] = r + 1
				Ri[rk + 2] = r + 2
				Ri[rk + 3] = r
				Ri[rk + 4] = r + 2
				Ri[rk + 5] = r + 3
				rk += 6
				r += 4
			# pitched roofs reserve six walls and use four
			for e in 2:
				w += 1
		po += np * 2
		to += nt
	var m := ArrayMesh.new()
	var a := []
	a.resize(Mesh.ARRAY_MAX)
	a[Mesh.ARRAY_VERTEX] = v
	a[Mesh.ARRAY_NORMAL] = n
	a[Mesh.ARRAY_TEX_UV] = uv
	a[Mesh.ARRAY_TEX_UV2] = uv2
	a[Mesh.ARRAY_CUSTOM0] = cu
	a[Mesh.ARRAY_INDEX] = ix
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a, [], {}, Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT)
	m.surface_set_material(0, Mats.facade)
	if Ri.size():
		a[Mesh.ARRAY_VERTEX] = Rv
		a[Mesh.ARRAY_NORMAL] = Rn
		a[Mesh.ARRAY_TEX_UV] = Ru
		a[Mesh.ARRAY_TEX_UV2] = null
		a[Mesh.ARRAY_CUSTOM0] = Rc
		a[Mesh.ARRAY_INDEX] = Ri
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a, [], {}, Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT)
		m.surface_set_material(1, Mats.roof)
	return m


static func _wall(w: int, c: int, nn: Vector3, ln: float, hw: float, style: int, seed: int, floors: int, fl: int,
		n: PackedVector3Array, uv2: PackedVector2Array, cu: PackedByteArray, ix: PackedInt32Array) -> void:
	var s := Vector2(ln, hw)
	var code := style | seed << 8 | mini(floors, 255) << 16 | fl << 24
	for q in 4:
		n[c + q] = nn
		uv2[c + q] = s
		cu.encode_u32((c + q) * 4, code)
	var k := w * 6
	ix[k] = c
	ix[k + 1] = c + 1
	ix[k + 2] = c + 2
	ix[k + 3] = c
	ix[k + 4] = c + 2
	ix[k + 5] = c + 3


## Penthouses, coolers and water tanks on flat roofs.
func _roof_gear(k: MeshKit) -> void:
	if not d.has("b_head"):
		return
	var h: PackedInt32Array = d.b_head
	var p: PackedFloat32Array = d.b_pts
	var t: PackedInt32Array = d.b_tri
	var po := 0
	var to := 0
	for i in h.size() / 11:
		var o := i * 11
		var np := h[o + 6]
		var nt := h[o + 9]
		var bh := h[o + 2] * 0.01
		if h[o + 7] == 0 and h[o + 5] >= 3 and nt >= 3 and bh < 80.0:
			var best := 0.0
			var c := Vector2.ZERO
			for e in range(0, nt, 3):
				var a := Vector2(p[po + t[to + e] * 2], p[po + t[to + e] * 2 + 1])
				var b := Vector2(p[po + t[to + e + 1] * 2], p[po + t[to + e + 1] * 2 + 1])
				var q := Vector2(p[po + t[to + e + 2] * 2], p[po + t[to + e + 2] * 2 + 1])
				var ar := absf((b - a).cross(q - a))
				if ar > best:
					best = ar
					# towards the middle of the hypotenuse keeps clear of the edges
					c = (a + b + q) / 3.0
			if best > 70.0:
				var y := (h[o + 4] + h[o + 2]) * 0.01 - 0.9
				var ed := Vector2(p[po + 2] - p[po], p[po + 3] - p[po + 1]).angle()
				var bs := Basis(Vector3.UP, -ed)
				var s := minf(sqrt(best) * 0.13, 2.6)
				var sd := h[o + 1]
				k.box(Vector3(c.x, y + 1.4, c.y), Vector3(s, 1.4, s * 0.8), Color(0.50, 0.49, 0.47) * (0.8 + 0.4 * (sd % 7) / 7.0), bs)
				for u in 2 + sd % 3:
					var off := bs * Vector3(s + 1.0 + u * 1.3 if sd % 2 else -s - 1.0 - u * 1.3, 0, -0.6)
					if s > 1.2:
						k.box(Vector3(c.x, y + 0.7, c.y) + off, Vector3(0.45, 0.65, 0.38), Color(0.56, 0.56, 0.54), bs)
				if h[o] == APARTMENT and sd % 3 == 0:
					k.box(Vector3(c.x, y + 3.9, c.y), Vector3(1.0, 0.9, 1.0), Color(0.62, 0.62, 0.56), bs)
		po += np * 2
		to += nt


# --------------------------------------------------------- elevated structures
func _decks(k: MeshKit, road: MeshKit, walk: MeshKit, white: MeshKit) -> void:
	if not d.has("deck_h"):
		return
	var h: PackedInt32Array = d.deck_h
	var v: PackedFloat32Array = d.deck_v
	var o := 0
	var conc := Color(0.36, 0.355, 0.345)
	for i in range(0, h.size(), 13):
		var np := h[i + 1]
		var cls := h[i + 2]
		var lf := h[i + 3]
		var lb := h[i + 4]
		var oneway := h[i + 5] == 1
		var flat := h[i + 7] == 1
		var internal := h[i + 8] == 1
		var hw := h[i + 9] * 0.005
		var sl := h[i + 10] * 0.01
		var sr := h[i + 11] * 0.01
		var s := h[i + 12] * 0.1
		var thick := 0.9 if flat else 1.7
		var wl := hw + sl
		var wr := hw + sr
		for j in np - 1:
			var a := o + j * 7
			var b := a + 7
			var pa := Vector3(v[a], v[a + 1], v[a + 2])
			var pb := Vector3(v[b], v[b + 1], v[b + 2])
			var na := Vector3(v[a + 3], 0, v[a + 4])
			var nb := Vector3(v[b + 3], 0, v[b + 4])
			_strip(road, pa, pb, na, nb, hw, -hw, 0.0)
			if sl > 0.2:
				_strip(walk, pa, pb, na, nb, wl, hw, 0.15)
				k.quad(pa + na * hw + Vector3(0, 0.15, 0), pb + nb * hw + Vector3(0, 0.15, 0), pb + nb * hw, pa + na * hw, conc)
			if sr > 0.2:
				_strip(walk, pa, pb, na, nb, -hw, -wr, 0.15)
				k.quad(pb - nb * hw + Vector3(0, 0.15, 0), pa - na * hw + Vector3(0, 0.15, 0), pa - na * hw, pb - nb * hw, conc)
			var low := pa.y - v[a + 5] < thick + 0.2 and pb.y - v[b + 5] < thick + 0.2
			var th := thick
			if low:
				th = maxf(maxf(pa.y - v[a + 5], pb.y - v[b + 5]) + 0.6, 0.6)
			var bits := int(v[a + 6]) & int(v[b + 6])
			for side in 2:
				var sg := 1.0 if side == 0 else -1.0
				var e := (wl if side == 0 else wr) * sg
				var qa := pa + na * e
				var qb := pb + nb * e
				var t := sg * 0.25
				var up := 0.0
				if bits & (1 << side):
					up = 1.0
					var y0 := 0.15 if (sl if side == 0 else sr) > 0.2 else 0.0
					_face(k, qa + Vector3(0, up, 0), qb + Vector3(0, up, 0), qb + Vector3(0, y0, 0), qa + Vector3(0, y0, 0), conc * 1.12, side == 1)
					_face(k, qa + na * t + Vector3(0, up, 0), qb + nb * t + Vector3(0, up, 0), qb + Vector3(0, up, 0), qa + Vector3(0, up, 0), conc * 1.2, side == 1)
				# outer face and the sloping underside of the girder
				var oa := qa + na * t
				var ob := qb + nb * t
				_face(k, ob + Vector3(0, up, 0), oa + Vector3(0, up, 0), oa + Vector3(0, -0.45, 0), ob + Vector3(0, -0.45, 0), conc * 1.05, side == 1)
				var ia := pa + na * e * (0.95 if flat or low else 0.62) + Vector3(0, -th, 0)
				var ib := pb + nb * e * (0.95 if flat or low else 0.62) + Vector3(0, -th, 0)
				_face(k, ob + Vector3(0, -0.45, 0), oa + Vector3(0, -0.45, 0), ia, ib, conc * 0.85, side == 1)
				if side == 0:
					var ja := pa - na * wr * (0.95 if flat or low else 0.62) + Vector3(0, -th, 0)
					var jb := pb - nb * wr * (0.95 if flat or low else 0.62) + Vector3(0, -th, 0)
					if not low:
						k.quad(ia, ib, jb, ja, conc * 0.8)
			# lane paint
			var ln := pa.distance_to(pb)
			if not internal:
				var half := (lf + lb) * LANE_W * 0.5
				half = minf(half, hw - 0.2)
				_strip(white, pa, pb, na, nb, half + 0.075, half - 0.075, 0.02)
				_strip(white, pa, pb, na, nb, -half + 0.075, -half - 0.075, 0.02)
				if not oneway:
					_strip(white, pa, pb, na, nb, 0.08, -0.08, 0.02)
				var step := 14.0 if cls == 0 else 10.0
				var on := 6.0 if cls == 0 else 5.0
				for q in range(1, lf + lb):
					if not oneway and q == lf:
						continue
					var off := half - LANE_W * q
					var u := floorf(s / step) * step
					while u < s + ln:
						var u0 := maxf(u, s)
						var u1 := minf(u + on, s + ln)
						if u1 > u0 + 0.05:
							var f0 := (u0 - s) / ln
							var f1 := (u1 - s) / ln
							_strip(white, pa.lerp(pb, f0), pa.lerp(pb, f1), na.lerp(nb, f0), na.lerp(nb, f1), off + 0.075, off - 0.075, 0.02)
						u += step
			s += ln
		o += np * 7


static func _face(k: MeshKit, a: Vector3, b: Vector3, c: Vector3, e: Vector3, col: Color, flip: bool) -> void:
	if flip:
		k.quad(b, a, e, c, col)
	else:
		k.quad(a, b, c, e, col)


## Horizontal ribbon between two lateral offsets (left positive).
static func _strip(k: MeshKit, pa: Vector3, pb: Vector3, na: Vector3, nb: Vector3, l: float, r: float, y: float) -> void:
	var u := Vector3(0, y, 0)
	k.quad(pa + na * l + u, pb + nb * l + u, pb + nb * r + u, pa + na * r + u, Color.WHITE)


func _piers(k: MeshKit) -> void:
	var c: PackedFloat32Array = d.get("pier", PackedFloat32Array())
	var conc := Color(0.38, 0.375, 0.36)
	for i in range(0, c.size(), 8):
		var top := Vector3(c[i], c[i + 1] - 1.6, c[i + 2])
		var hd := c[i + 3]
		var h := c[i + 4]
		var hw := c[i + 5]
		var a := c[i + 6]
		var b := c[i + 7]
		var left := Vector3(sin(hd), 0, -cos(hd))
		var bs := Basis(Vector3.UP, -hd)
		var foot := h - 1.6 + 0.8
		if absf(a - b) < 0.01:
			var w := 0.75 if hw < 2.5 else 1.0
			k.box(top + left * a + Vector3(0, -foot * 0.5 - 0.5, 0), Vector3(w, foot * 0.5, w * 1.15), conc, bs)
			var reach := hw * 0.85
			k.box(top + Vector3(0, -0.4, 0), Vector3(w, 0.45, maxf(reach, absf(a) + w)), conc * 1.05, bs)
			k.box(top + left * a * 0.6 + Vector3(0, -1.1, 0), Vector3(w * 0.98, 0.5, reach * 0.6), conc, bs)
		else:
			for q: float in [a, b]:
				k.box(top + left * q + Vector3(0, -foot * 0.5 - 0.4, 0), Vector3(0.9, foot * 0.5, 0.9), conc, bs)
			k.box(top + left * (a + b) * 0.5 + Vector3(0, -0.7, 0), Vector3(0.95, 0.8, absf(a - b) * 0.5 + 0.9), conc * 1.05, bs)


func _rails(k: MeshKit) -> void:
	if not d.has("rail_h"):
		return
	var h: PackedInt32Array = d.rail_h
	var v: PackedFloat32Array = d.rail_v
	var o := 0
	var conc := Color(0.40, 0.395, 0.38)
	var steel := Color(0.33, 0.27, 0.23)
	for i in range(0, h.size(), 2):
		var np := h[i]
		var deck := h[i + 1] == 1
		var pts: Array[Vector3] = []
		for j in np:
			pts.append(Vector3(v[o + j * 4], v[o + j * 4 + 1], v[o + j * 4 + 2]))
		for j in np - 1:
			var pa := pts[j]
			var pb := pts[j + 1]
			var da := (pts[mini(j + 1, np - 1)] - pts[maxi(j - 1, 0)]) * Vector3(1, 0, 1)
			var db := (pts[mini(j + 2, np - 1)] - pts[j]) * Vector3(1, 0, 1)
			var na := RoadGraph.left_of(da.normalized())
			var nb := RoadGraph.left_of(db.normalized())
			var y := 0.12
			if deck:
				_strip(k, pa, pb, na, nb, 2.3, -2.3, 0.0)
				for q in range(k.col.size() - 4, k.col.size()):
					k.col[q] = conc * 0.75
				for side in 2:
					var sg := 1.0 if side == 0 else -1.0
					var a := pa + na * 2.3 * sg
					var b := pb + nb * 2.3 * sg
					_face(k, a + Vector3(0, 0.95, 0), b + Vector3(0, 0.95, 0), b, a, conc, side == 1)
					var oa := a + na * sg * 0.2
					var ob := b + nb * sg * 0.2
					_face(k, oa + Vector3(0, 0.95, 0), ob + Vector3(0, 0.95, 0), b + Vector3(0, 0.95, 0), a + Vector3(0, 0.95, 0), conc * 1.1, side == 1)
					_face(k, ob + Vector3(0, 0.95, 0), oa + Vector3(0, 0.95, 0), oa + Vector3(0, -1.5, 0), ob + Vector3(0, -1.5, 0), conc * 0.95, side == 1)
				k.quad(pa + na * 2.5 + Vector3(0, -1.5, 0), pb + nb * 2.5 + Vector3(0, -1.5, 0), pb - nb * 2.5 + Vector3(0, -1.5, 0), pa - na * 2.5 + Vector3(0, -1.5, 0), conc * 0.7)
				y = 0.22
			for g: float in [0.5335, -0.5335]:
				var u := Vector3(0, y, 0)
				k.quad(pa + na * (g + 0.035) + u, pb + nb * (g + 0.035) + u, pb + nb * (g - 0.035) + u, pa + na * (g - 0.035) + u, Color(0.42, 0.40, 0.39))
				for sg: float in [0.035, -0.035]:
					_face(k, pa + na * (g + sg) + u, pb + nb * (g + sg) + u, pb + nb * (g + sg), pa + na * (g + sg), steel, sg > 0)
			var ln := pa.distance_to(pb)
			var f := pa.direction_to(pb)
			var q := 0.4
			while q < ln:
				var c := pa + f * q + Vector3(0, y - 0.12, 0)
				var side := RoadGraph.left_of(f)
				k.quad(c + side * 1.0 - f * 0.11, c + side * 1.0 + f * 0.11, c - side * 1.0 + f * 0.11, c - side * 1.0 - f * 0.11, Color(0.33, 0.32, 0.31))
				q += 0.75
		o += np * 4


# ------------------------------------------------------------------- objects
static func _xf(b: PackedFloat32Array, x: float, y: float, z: float, h: float, sx := 1.0, sy := 1.0, sz := 1.0) -> void:
	var c := cos(h)
	var s := sin(h)
	b.append_array([c * sx, 0.0, -s * sz, x, 0.0, sy, 0.0, y, s * sx, 0.0, c * sz, z])


static func _multi(root: Node3D, m: Mesh, buf: PackedFloat32Array, name: String, custom := false, shadow := true, reach := 0.0) -> void:
	var stride := 16 if custom else 12
	if buf.is_empty() or m == null:
		return
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = custom
	mm.mesh = m
	mm.instance_count = buf.size() / stride
	mm.buffer = buf
	var n := MultiMeshInstance3D.new()
	n.name = name
	n.multimesh = mm
	n.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if shadow else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if reach > 0.0:
		n.visibility_range_end = reach
	root.add_child(n)


func _instances(root: Node3D) -> void:
	var a: PackedFloat32Array = d.get("inst", PackedFloat32Array())
	var buf := {}
	var pools := PackedFloat32Array()
	var lamps := PackedVector3Array()
	for i in range(0, a.size(), 6):
		var type := int(a[i])
		var x := a[i + 1]
		var z := a[i + 2]
		var h := a[i + 3]
		var par := a[i + 4]
		var y := terrain.height(origin.x + x, origin.z + z) + a[i + 5]
		var key: int = type
		if type == Props.SPEEDSIGN:
			key = 1000 + int(par)
		if not buf.has(key):
			buf[key] = PackedFloat32Array()
		var b: PackedFloat32Array = buf[key]
		match type:
			Props.GINKGO, Props.ZELKOVA:
				var s := par * 0.01 * (0.92 if type == Props.GINKGO else 0.85)
				_xf(b, x, y - 0.05, z, h, s, s, s)
			Props.HEDGE:
				_xf(b, x, y - 0.1, z, h, 1.0, 1.0, maxf(par / 40.0, 0.5))
			Props.TXT_STOP:
				_xf(b, x, y, z, h)
				b.append_array([0.0, 0, 0, 0])
			Props.TXT_SPEED:
				_xf(b, x, y, z, h)
				b.append_array([clampf(roundf(par / 10.0) - 1.0, 1.0, 7.0), 0, 0, 0])
			Props.ARROW:
				_xf(b, x, y, z, h)
				b.append_array([8.0 + par, 0, 0, 0])
			_:
				_xf(b, x, y, z, h)
		buf[key] = b
		if type == Props.LAMP:
			var c := cos(h)
			var s := sin(h)
			lamps.append(origin + Vector3(x + c * 2.35, y + 8.2, z + s * 2.35))
			_xf(pools, x + c * 3.0, y - a[i + 5], z + s * 3.0, h)
		elif type == Props.POLE:
			lamps.append(origin + Vector3(x + cos(h) * 0.9, y + 5.3, z + sin(h) * 0.9))
			_xf(pools, x + cos(h) * 1.2, y, z + sin(h) * 1.2, h, 0.6, 1.0, 0.6)
	for key: int in buf:
		var mesh: Mesh = Props.speed_sign(key - 1000) if key >= 1000 else Props.mesh.get(key)
		var text := key in [Props.TXT_STOP, Props.TXT_SPEED, Props.ARROW]
		var small := key in [Props.MANHOLE, Props.GUARD, Props.POSTBOX, Props.VENDING] or text
		_multi(root, mesh, buf[key], "i%d" % key, text, not text and key != Props.MANHOLE, 220.0 if small else 0.0)
	_multi(root, Props.light_pool, pools, "pools", false, false)
	root.set_meta("lamps", lamps)


func _signal_heads(root: Node3D) -> void:
	var c: PackedFloat32Array = d.get("signal", PackedFloat32Array())
	var pole := PackedFloat32Array()
	var arm := PackedFloat32Array()
	var head := PackedFloat32Array()
	var arrow := PackedFloat32Array()
	var ped := PackedFloat32Array()
	for i in range(0, c.size(), 8):
		var x := c[i]
		var y := c[i + 1]
		var z := c[i + 2]
		var h := c[i + 3]
		var p := Signals.plan(int(c[i + 5]), int(c[i + 6]))
		var cu := [p.x, p.y, p.z, p.w]
		if int(c[i + 7]) == 1:
			_xf(ped, x, y, z, h)
			ped.append_array(cu)
			continue
		var l := c[i + 4]
		_xf(pole, x, y, z, h)
		_xf(arm, x, y, z, h, 1.0, 1.0, l)
		# the arm reaches right of travel, over the carriageway
		var hx := x - sin(h) * l
		var hz := z + cos(h) * l
		_xf(head, hx, y + 0.12, hz, h)
		head.append_array(cu)
		if p.z > 0.0:
			_xf(arrow, hx, y + 0.12, hz, h)
			arrow.append_array(cu)
	_multi(root, Props.sig_pole, pole, "sig_pole")
	_multi(root, Props.sig_arm, arm, "sig_arm")
	_multi(root, Props.sig_head, head, "sig_head", true)
	_multi(root, Props.sig_arrow, arrow, "sig_arrow", true)
	_multi(root, Props.sig_ped, ped, "sig_ped", true)


func _wires(root: Node3D) -> void:
	var c: PackedFloat32Array = d.get("wire", PackedFloat32Array())
	if c.is_empty():
		return
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var uv := PackedVector2Array()
	var ix := PackedInt32Array()
	for i in range(0, c.size(), 6):
		var a := Vector3(c[i], c[i + 1], c[i + 2])
		var b := Vector3(c[i + 3], c[i + 4], c[i + 5])
		var side := RoadGraph.left_of((b - a) * Vector3(1, 0, 1)).normalized()
		# height, lateral offset, sag, radius
		for w: Array in [[11.25, -0.85, 0.45, 0.008], [11.25, 0.0, 0.45, 0.008], [11.25, 0.85, 0.45, 0.008], [10.25, -0.85, 0.5, 0.01],
				[10.25, 0.85, 0.5, 0.01], [8.75, 0.3, 0.6, 0.016], [6.35, 0.12, 0.65, 0.022], [6.05, 0.1, 0.7, 0.014]]:
			_wire(v, n, uv, ix, a + side * w[1] + Vector3(0, w[0], 0), b + side * w[1] + Vector3(0, w[0], 0), w[2], w[3])
		# service drop to a house
		var r := absi(hash(Vector2(a.x, a.z)))
		var out := side * (6.5 if r % 2 else -6.5) + (b - a).normalized() * float(r % 7 - 3)
		_wire(v, n, uv, ix, a + Vector3(0, 8.6, 0), a + out + Vector3(0, 5.2, 0), 0.35, 0.01)
	var m := ArrayMesh.new()
	var arr := []
	arr.resize(Mesh.ARRAY_MAX)
	arr[Mesh.ARRAY_VERTEX] = v
	arr[Mesh.ARRAY_NORMAL] = n
	arr[Mesh.ARRAY_TEX_UV] = uv
	arr[Mesh.ARRAY_INDEX] = ix
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr)
	m.surface_set_material(0, Mats.wire)
	var node := _mesh_node(m, "wires", false)
	node.visibility_range_end = 260.0
	root.add_child(node)


static func _wire(v: PackedVector3Array, n: PackedVector3Array, uv: PackedVector2Array, ix: PackedInt32Array, a: Vector3, b: Vector3, sag: float, r: float) -> void:
	var seg := 8
	var o := v.size()
	var t := (b - a).normalized()
	for s in seg + 1:
		var f := float(s) / seg
		var p := a.lerp(b, f) - Vector3(0, sag * 4.0 * f * (1.0 - f), 0)
		v.append_array([p, p])
		n.append_array([t, t])
		uv.append_array([Vector2(-1, r), Vector2(1, r)])
		if s < seg:
			var k := o + s * 2
			ix.append_array([k, k + 1, k + 2, k + 2, k + 1, k + 3])


# ----------------------------------------------------------------- collision
func _collision(root: Node3D) -> void:
	var ground := PackedVector3Array()
	for nm: String in ["land", "road", "walk"]:
		if d.has(nm + "_i"):
			var v: PackedVector3Array = d[nm + "_v"]
			var ix: PackedInt32Array = d[nm + "_i"]
			var o := ground.size()
			ground.resize(o + ix.size())
			for i in ix.size():
				ground[o + i] = v[ix[i]]
	var deck := MeshKit.new()
	var solid := MeshKit.new()
	_decks(solid, deck, deck, MeshKit.new())
	for i in deck.idx:
		ground.append(deck.v[i])
	_piers(solid)
	_quay(solid)
	var walls := PackedVector3Array()
	for i in solid.idx:
		walls.append(solid.v[i])
	if d.has("b_head"):
		var h: PackedInt32Array = d.b_head
		var p: PackedFloat32Array = d.b_pts
		var po := 0
		for i in range(0, h.size(), 11):
			var np := h[i + 6]
			if h[i + 3] < 300:
				var y0 := (h[i + 4] + h[i + 3]) * 0.01 - 1.5
				var up := Vector3(0, minf(h[i + 2] * 0.01, 7.0) + 1.5, 0)
				for e in np:
					var a := Vector3(p[po + e * 2], y0, p[po + e * 2 + 1])
					var q := ((e + 1) % np) * 2
					var b := Vector3(p[po + q], y0, p[po + q + 1])
					walls.append_array([a, b, a + up, b, b + up, a + up])
			po += np * 2
	var inst: PackedFloat32Array = d.get("inst", PackedFloat32Array())
	for i in range(0, inst.size(), 6):
		var type := int(inst[i])
		var r := 0.0
		var hgt := 2.5
		match type:
			Props.LAMP, Props.STOPSIGN, Props.SPEEDSIGN, Props.BUSSTOP: r = 0.09
			Props.POLE, Props.GINKGO, Props.ZELKOVA: r = 0.19
			Props.VENDING: r = 0.42
			Props.POSTBOX: r = 0.25
			Props.GUARD: r = -1.0
			Props.HEDGE: r = -2.0
		if r == 0.0:
			continue
		var c := Vector3(inst[i + 1], 0, inst[i + 2])
		c.y = terrain.height(origin.x + c.x, origin.z + c.z) + inst[i + 5]
		if r < 0.0:
			var f := Vector3(cos(inst[i + 3]), 0, sin(inst[i + 3])) * (1.5 if r > -1.5 else 1.0)
			var u := Vector3(0, 0.85 if r > -1.5 else 0.7, 0)
			walls.append_array([c - f, c + f, c - f + u, c + f, c + f + u, c - f + u])
		else:
			_prism(walls, c, r, hgt)
	var sig: PackedFloat32Array = d.get("signal", PackedFloat32Array())
	for i in range(0, sig.size(), 8):
		_prism(walls, Vector3(sig[i], sig[i + 1], sig[i + 2]), 0.11, 2.5)
	for s: Array in [[ground, 1, "col_ground"], [walls, 2, "col_walls"]]:
		var f: PackedVector3Array = s[0]
		if f.is_empty():
			continue
		var shape := ConcavePolygonShape3D.new()
		shape.backface_collision = true
		shape.set_faces(f)
		var body := StaticBody3D.new()
		body.name = s[2]
		body.collision_layer = s[1]
		body.collision_mask = 0
		var cs := CollisionShape3D.new()
		cs.shape = shape
		body.add_child(cs)
		root.add_child(body)


static func _prism(w: PackedVector3Array, c: Vector3, r: float, h: float) -> void:
	var u := Vector3(0, h, 0)
	for i in 4:
		var a := c + Vector3(cos(i * PI / 2), 0, sin(i * PI / 2)) * r
		var b := c + Vector3(cos((i + 1) * PI / 2), 0, sin((i + 1) * PI / 2)) * r
		w.append_array([a, b, a + u, b, b + u, a + u])
