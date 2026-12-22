class_name FarView
extends RefCounted
## Distant skyline, coarse ground and water behind the streamed tiles.


static func build(c: City) -> Node3D:
	var root := Node3D.new()
	root.name = "far"
	_ground(c, root)
	_towers(c, root)
	return root


static func _ground(c: City, root: Node3D) -> void:
	var t := c.terrain
	var k := MeshKit.new()
	var step := 4
	var v := PackedVector3Array()
	var ix := PackedInt32Array()
	var nx := (t.gx - 1) / step + 1
	var nz := (t.gz - 1) / step + 1
	for j in nz:
		for i in nx:
			v.append(Vector3(t.x0 + i * step * t.cell, t.h[mini(j * step, t.gz - 1) * t.gx + mini(i * step, t.gx - 1)] - 5.0, t.z0 + j * step * t.cell))
	for j in nz - 1:
		for i in nx - 1:
			var a := j * nx + i
			ix.append_array([a, a + 1, a + nx + 1, a, a + nx + 1, a + nx])
	var m := ArrayMesh.new()
	var arr := []
	arr.resize(Mesh.ARRAY_MAX)
	arr[Mesh.ARRAY_VERTEX] = v
	arr[Mesh.ARRAY_INDEX] = ix
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr)
	m.surface_set_material(0, Mats.shader("far_ground", {"noise": load("res://assets/textures/noise.png")}))
	root.add_child(TileBuilder._mesh_node(m, "ground", false))
	# open water beyond the map edge and under the bay
	var bg := c.pack.block("mapbg")
	if bg.has("water_v"):
		var w: PackedVector2Array = bg.water_v
		v = PackedVector3Array()
		for p in w:
			v.append(Vector3(p.x, t.height(p.x, p.y) - 3.6, p.y))
		arr[Mesh.ARRAY_VERTEX] = v
		arr[Mesh.ARRAY_INDEX] = bg.water_i
		m = ArrayMesh.new()
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr)
		m.surface_set_material(0, Mats.water)
		root.add_child(TileBuilder._mesh_node(m, "water", false))


static func _towers(c: City, root: Node3D) -> void:
	var f: PackedFloat32Array = c.pack.block("far").get("far", PackedFloat32Array())
	var beacons := PackedFloat32Array()
	var groups := {}
	for i in range(0, f.size(), 15):
		var g := Vector2i(int(f[i]) / 8, int(f[i + 1]) / 8)
		if not groups.has(g):
			groups[g] = PackedInt32Array()
		var l: PackedInt32Array = groups[g]
		l.append(i)
		groups[g] = l
		if f[i + 11] - f[i + 10] > 60.0:
			for q in [0, 2]:
				TileBuilder._xf(beacons, f[i + 2 + q * 2], f[i + 11] + 0.6, f[i + 3 + q * 2], 0.0)
	for g: Vector2i in groups:
		var v := PackedVector3Array()
		var n := PackedVector3Array()
		var uv := PackedVector2Array()
		var uv2 := PackedVector2Array()
		var c0 := PackedByteArray()
		var c1 := PackedFloat32Array()
		var ix := PackedInt32Array()
		for i: int in groups[g]:
			var y0 := f[i + 10]
			var y1 := f[i + 11]
			var code := int(f[i + 12]) | int(f[i + 13]) << 8 | mini(int(f[i + 14]), 255) << 16
			for e in 5:
				var o := v.size()
				var ln := 1.0
				if e < 4:
					var a := Vector2(f[i + 2 + e * 2], f[i + 3 + e * 2])
					var b := Vector2(f[i + 2 + (e + 1) % 4 * 2], f[i + 3 + (e + 1) % 4 * 2])
					var d := b - a
					ln = d.length()
					var nn := Vector3(d.y, 0, -d.x) / maxf(ln, 0.01)
					v.append_array([Vector3(b.x, y1, b.y), Vector3(a.x, y1, a.y), Vector3(a.x, y0 - 6, a.y), Vector3(b.x, y0 - 6, b.y)])
					n.append_array([nn, nn, nn, nn])
				else:
					for q in 4:
						v.append(Vector3(f[i + 2 + q * 2], y1, f[i + 3 + q * 2]))
						n.append(Vector3.UP)
				uv.append_array([Vector2(0, y1 - y0), Vector2(ln, y1 - y0), Vector2(ln, -6), Vector2(0, -6)])
				for q in 4:
					uv2.append(Vector2(ln, y1 - y0))
					c0.resize(c0.size() + 4)
					c0.encode_u32(c0.size() - 4, code | (4 if e == 4 else 0) << 24)
					c1.append_array([f[i], f[i + 1]])
				ix.append_array([o, o + 1, o + 2, o, o + 2, o + 3])
		var m := ArrayMesh.new()
		var arr := []
		arr.resize(Mesh.ARRAY_MAX)
		arr[Mesh.ARRAY_VERTEX] = v
		arr[Mesh.ARRAY_NORMAL] = n
		arr[Mesh.ARRAY_TEX_UV] = uv
		arr[Mesh.ARRAY_TEX_UV2] = uv2
		arr[Mesh.ARRAY_CUSTOM0] = c0
		arr[Mesh.ARRAY_CUSTOM1] = c1
		arr[Mesh.ARRAY_INDEX] = ix
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr, [], {},
			Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT | Mesh.ARRAY_CUSTOM_RG_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT)
		m.surface_set_material(0, Mats.facade_far)
		root.add_child(TileBuilder._mesh_node(m, "towers", false))
	# aviation obstacle lights
	var q := QuadMesh.new()
	q.size = Vector2(1, 1)
	q.material = Mats.shader("beacon")
	TileBuilder._multi(root, q, beacons, "beacons", false, false)
