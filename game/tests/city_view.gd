extends Node3D
## Renders street scenes: -- region=tokyo at=139.7671,35.6812 yaw=90 h=1.5 hour=14 rain=0 out=/tmp/x
var args := {}

func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=")
		args[kv[0]] = kv[1]
	var c := City.new()
	c.view_tiles = int(args.get("view", "3"))
	add_child(c)
	var t0 := Time.get_ticks_msec()
	c.load_region(args.get("region", "tokyo"))
	print("load ", Time.get_ticks_msec() - t0, " ms  edges ", c.graph.count)
	var cam := Camera3D.new()
	cam.far = 9000
	cam.near = 0.08
	add_child(cam)
	var shots: PackedStringArray = args.get("shots", "a:139.7671,35.6812,90,1.5,14,0,0.3").split(";")
	for s in shots:
		var nm := s.get_slice(":", 0)
		var v := s.get_slice(":", 1).split_floats(",")
		# lon, lat, yaw(deg clockwise from north), height, hour, rain, cloud, pitch, fov
		var x := (v[0] - float(c.meta.origin[0])) * float(c.meta.scale[0])
		var z := -(v[1] - float(c.meta.origin[1])) * float(c.meta.scale[1])
		var p := Vector3(x, 0, z)
		if args.get("snap", "1") == "1":
			var r := c.graph.nearest(Vector3(x, c.terrain.height(x, z), z), 120.0, 0, RoadGraph.DECK)
			if r:
				var w: int = r.e * 2
				var d := c.graph.way_dir(w, r.s)
				if v[2] >= 0 and d.dot(Vector3(sin(deg_to_rad(v[2])), 0, -cos(deg_to_rad(v[2])))) < 0 or v[2] < 0 and false:
					w += 1
				var ss: float = r.s if w & 1 == 0 else c.graph.length(r.e) - r.s
				p = c.graph.lane_point(w, 0, ss)
				d = c.graph.way_dir(w, ss)
				cam.rotation.y = atan2(-d.x, -d.z)
				print(nm, " on ", c.graph.road_name(r.e), " w ", c.graph.width(r.e), " cls ", c.graph.cls(r.e))
		else:
			p.y = c.terrain.height(x, z)
			cam.rotation.y = -deg_to_rad(v[2])
		cam.position = p + Vector3(0, v[3], 0)
		cam.rotation.x = deg_to_rad(v[7]) if v.size() > 7 else 0.0
		cam.fov = v[8] if v.size() > 8 else 62.0
		c.focus = cam.position
		c.sky.hour = v[4]
		c.sky.set_weather(v[6], v[5], true)
		Mats.ginkgo_leaf.set_shader_parameter("autumn", 0.8)
		Mats.tree_leaf.set_shader_parameter("autumn", 0.35)
		t0 = Time.get_ticks_msec()
		get_viewport().disable_3d = true
		await get_tree().process_frame
		while not (c.loaded_near() and c.progress() >= 1.0) and Time.get_ticks_msec() - t0 < 60000:
			await get_tree().process_frame
		get_viewport().disable_3d = false
		print("  tiles ", Time.get_ticks_msec() - t0, " ms")
		for i in int(args.get("frames", "10")):
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("%s_%s.png" % [args.get("out", "/tmp/city"), nm])
		print("  draw calls ", RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME), " prims ", RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME))
	get_tree().quit()
