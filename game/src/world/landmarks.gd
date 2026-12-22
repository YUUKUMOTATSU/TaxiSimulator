class_name Landmarks
extends RefCounted
## Hand-built towers that footprint extrusion cannot describe.


static func build(c: City) -> void:
	for l: Dictionary in c.meta.get("landmarks", []):
		var n: MeshInstance3D = null
		match l.id:
			"tokyo_tower": n = _tokyo_tower(float(l.height))
			"skytree": n = _skytree(float(l.height))
		if n:
			n.position = Vector3(l.x, c.terrain.height(l.x, l.z), l.z)
			n.name = l.id
			c.add_child(n)


## Half width of the Tokyo Tower legs at relative height t.
static func _tt(t: float) -> float:
	return 40.0 * pow(1.0 - t, 2.6) + 2.2 * (1.0 - t) + 0.6


static func _tokyo_tower(h: float) -> MeshInstance3D:
	var k := MeshKit.new()
	k.surf = Vector2(0.5, 0.1)
	var red := Color(0.62, 0.085, 0.02)
	var white := Color(0.78, 0.78, 0.76)
	var bands := 26
	var top := 0.86
	for i in bands:
		var t0 := top * i / bands
		var t1 := top * (i + 1) / bands
		var y0 := h * t0
		var y1 := h * t1
		var col := red if int(t0 * 11.0) % 2 == 0 or t0 < 0.45 else white
		var w0 := _tt(t0)
		var w1 := _tt(t1)
		var r := lerpf(1.1, 0.22, t0 / top)
		for q in 4:
			var c0 := Vector3([1, 1, -1, -1][q], 0, [1, -1, -1, 1][q])
			var c1 := Vector3([1, 1, -1, -1][(q + 1) % 4], 0, [1, -1, -1, 1][(q + 1) % 4])
			var a0 := c0 * w0 + Vector3(0, y0, 0)
			var a1 := c0 * w1 + Vector3(0, y1, 0)
			var b0 := c1 * w0 + Vector3(0, y0, 0)
			var b1 := c1 * w1 + Vector3(0, y1, 0)
			k.tube(a0, a1, r, r * 0.95, col, 4)
			if i >= 5:      # legs join above the arches
				k.tube(a0, b1, r * 0.45, r * 0.45, col, 4)
				k.tube(b0, a1, r * 0.45, r * 0.45, col, 4)
				k.tube(a1, b1, r * 0.5, r * 0.5, col, 4)
			else:           # each leg is a lattice of its own
				var s := lerpf(9.0, 6.0, i / 5.0)
				for ax: Vector3 in [Vector3(-c0.x, 0, 0), Vector3(0, 0, -c0.z)]:
					k.tube(a0 + ax * s, a1 + ax * s, r * 0.8, r * 0.75, col, 4)
					k.tube(a0, a1 + ax * s, r * 0.4, r * 0.4, col, 4)
					k.tube(a0 + ax * s, a1, r * 0.4, r * 0.4, col, 4)
				if i == 4:
					k.tube(a1, b1, r, r, col, 4)
	# main deck, top deck, foot town and mast
	for f: Array in [[0.42, 13.5, 5.2], [0.445, 13.5, 4.2], [0.75, 5.0, 4.5]]:
		var y: float = h * f[0]
		k.box(Vector3(0, y, 0), Vector3(f[1], f[2] * 0.5, f[1]), white)
		k.surf = Vector2(0.1, 0.0)
		k.box(Vector3(0, y + 0.3, 0), Vector3(f[1] + 0.06, f[2] * 0.22, f[1] + 0.06), Color(0.95, 0.88, 0.70, 0.93))
		k.surf = Vector2(0.5, 0.1)
	k.box(Vector3(0, 9, 0), Vector3(24, 9, 24), Color(0.55, 0.53, 0.50))
	for i in 5:
		var y0 := h * (top + 0.14 * i / 5.0)
		k.tube(Vector3(0, y0, 0), Vector3(0, h * (top + 0.14 * (i + 1) / 5.0), 0), 1.3 - i * 0.22, 1.1 - i * 0.22, red if i % 2 else white, 8)
	return TileBuilder._mesh_node(k.commit(Mats.shader("landmark", {"glow": Color(1.0, 0.42, 0.12), "height": h})), "tower")


static func _skytree(h: float) -> MeshInstance3D:
	var k := MeshKit.new()
	k.surf = Vector2(0.4, 0.3)
	var c := Color(0.66, 0.70, 0.74)
	var rad := func(t: float, a: float) -> float:
		# triangular foot that becomes round
		var tri := 34.0 * (1.0 - t * 1.05)
		var m := clampf(1.0 - t * 2.0, 0.0, 1.0)
		return maxf(tri * (1.0 - 0.32 * m * (0.5 - 0.5 * cos(a * 3.0))), 6.0) * (0.55 + 0.45 * (1.0 - t)) + 4.0
	var n := 18
	var rows := 44
	var top := 0.76
	for i in rows:
		var t0 := float(i) / rows
		var t1 := float(i + 1) / rows
		for q in n:
			var a0 := TAU * q / n
			var a1 := TAU * (q + 1) / n
			var p: Vector3 = Vector3(cos(a0), 0, sin(a0)) * rad.call(t0, a0) + Vector3(0, h * top * t0, 0)
			var u: Vector3 = Vector3(cos(a0), 0, sin(a0)) * rad.call(t1, a0) + Vector3(0, h * top * t1, 0)
			var w: Vector3 = Vector3(cos(a1), 0, sin(a1)) * rad.call(t1, a1) + Vector3(0, h * top * t1, 0)
			var z: Vector3 = Vector3(cos(a1), 0, sin(a1)) * rad.call(t0, a1) + Vector3(0, h * top * t0, 0)
			var r := lerpf(0.9, 0.35, t0)
			k.tube(p, u, r, r, c, 4)
			k.tube(p, w, r * 0.6, r * 0.6, c, 3)
			k.tube(z, u, r * 0.6, r * 0.6, c, 3)
	k.tube(Vector3.ZERO, Vector3(0, h * top, 0), 7.0, 5.0, Color(0.60, 0.63, 0.66), 14)
	for f: Array in [[0.535, 0.60, 15.0, 21.0], [0.70, 0.735, 11.0, 14.0]]:
		k.tube(Vector3(0, h * f[0], 0), Vector3(0, h * f[1], 0), f[2], f[3], Color(0.72, 0.75, 0.78), 28, true)
		k.tube(Vector3(0, h * (f[1] - 0.02), 0), Vector3(0, h * (f[1] - 0.01), 0), f[3] * 0.97 + 0.3, f[3] + 0.2, Color(0.90, 0.92, 0.95, 0.93), 28)
	k.tube(Vector3(0, h * top, 0), Vector3(0, h * 0.9, 0), 3.2, 2.6, c, 12)
	k.tube(Vector3(0, h * 0.9, 0), Vector3(0, h, 0), 1.6, 0.9, c, 8)
	return TileBuilder._mesh_node(k.commit(Mats.shader("landmark", {"glow": Color(0.32, 0.55, 1.0), "height": h})), "tower")
