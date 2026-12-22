extends Node3D
## Street scene with traffic and people: -- region=tokyo at=lon,lat,yaw car=jpntaxi hour=14 rain=0 cloud=0.3 run=6 cam=chase out=/tmp/x
var args := {}

func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=")
		args[kv[0]] = kv[1]
	var c := City.new()
	c.view_tiles = int(args.get("view", "3"))
	add_child(c)
	c.load_region(args.get("region", "tokyo"))
	var v := (args.at as String).split_floats(",")
	var x := (v[0] - float(c.meta.origin[0])) * float(c.meta.scale[0])
	var z := -(v[1] - float(c.meta.origin[1])) * float(c.meta.scale[1])
	var r := c.graph.nearest(Vector3(x, c.terrain.height(x, z), z), 120.0, RoadGraph.MAIN, RoadGraph.DECK)
	var w: int = r.e * 2
	if c.graph.way_dir(w, r.s).dot(Vector3(sin(deg_to_rad(v[2])), 0, -cos(deg_to_rad(v[2])))) < 0 and not c.graph.oneway(r.e):
		w += 1
	var s: float = r.s if w & 1 == 0 else c.graph.length(r.e) - r.s
	var pl := PlayerCar.new()
	add_child(pl)
	pl.setup(args.get("car", "jpntaxi"), args.get("livery", "indigo"))
	pl.freeze = true
	pl.place(c.graph.lane_point(w, 0, s), c.graph.way_dir(w, s))
	c.focus = pl.position
	c.sky.hour = float(args.get("hour", "14"))
	c.sky.set_weather(float(args.get("cloud", "0.3")), float(args.get("rain", "0")), true)
	pl.head = 1 if c.sky.night > 0.3 else 0
	pl.car.set_andon(true)
	pl._lamps(0.01)
	get_viewport().disable_3d = true
	var guard := 0
	while (not c.loaded_near() or c.progress() < 1.0) and guard < 3000:
		guard += 1
		await get_tree().process_frame
	var t := Traffic.new()
	add_child(t)
	t.setup(c, pl)
	var pp := People.new()
	add_child(pp)
	pp.setup(c, t, pl)
	for i in int(float(args.get("run", "6")) * 120):
		Signals.time += 1.0 / 120.0
		await get_tree().physics_frame
	get_viewport().disable_3d = false
	var cam := Camera3D.new()
	cam.far = 9000
	cam.near = 0.08
	cam.fov = 60
	add_child(cam)
	var f := pl.forward()
	var l := RoadGraph.left_of(f)
	var o := pl.global_position
	var views := {
		"chase": [o - f * 7.5 + Vector3(0, 2.6, 0), o + f * 6.0 + Vector3(0, 0.9, 0)],
		"walk": [o + l * 4.6 - f * 9.0 + Vector3(0, 1.7, 0), o + l * 4.0 + f * 10.0 + Vector3(0, 1.1, 0)],
		"front": [o + f * 8.0 - l * 3.0 + Vector3(0, 1.6, 0), o + Vector3(0, 0.8, 0)],
	}
	for n in (args.get("cam", "chase") as String).split(","):
		cam.look_at_from_position(views[n][0], views[n][1])
		for i in 14:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("%s_%s.png" % [args.get("out", "/tmp/scene"), n])
	print("cars ", t.cars.size(), " people ", pp.walkers.size())
	get_tree().quit()
