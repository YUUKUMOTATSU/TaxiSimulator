extends Node
## Screenshots of the running game: -- shots=menu | region=tokyo hour=9 seed=1 seconds=40 cams=chase,cockpit at=hail,drive,time out=/tmp/x
var args := {}
var main: Main

func _snap(n: String, frames := 10) -> void:
	get_viewport().disable_3d = false
	for i in int(args.get("frames", frames)):
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png("%s_%s.png" % [args.out, n])
	print("shot ", n)


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=")
		args[kv[0]] = kv[1]
	Game.file = "user://view_test.json"
	Settings.lang = args.get("lang", "zh")
	Settings.view_tiles = int(args.get("view", "3"))
	seed(int(args.get("seed", "1")))
	main = Main.new()
	add_child(main)
	if args.has("shots"):
		await _menus()
	else:
		await _drive()
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.file))
	get_tree().quit()


func _menus() -> void:
	await _snap("title", 4)
	(main.page as TitleScreen)._show_new()
	await _snap("new", 4)
	Game.p = Game.fresh("山田 太郎" if Settings.lang == "ja" else "新人司机", "tokyo")
	Game.p.cash = 12800000
	Game.p.status = "owner"
	Game.p.stats = {"trips": 128, "sales": 312400, "km": 1210.4, "paid_km": 640.2, "shifts": 9, "fines": 9000, "best_fare": 6900, "best_day": 48200, "earned": 200000}
	Game.p.cars = [{"id": "jpntaxi", "livery": "indigo", "plate": 3, "fuel": 0.7, "damage": 0.08, "dirt": 0.3, "odo": 5120.0}, {"id": "comfort", "livery": "green", "plate": 4, "fuel": 0.9, "damage": 0.02, "dirt": 0.1, "odo": 322120.0}]
	Game.p.car = 0
	Game.p.staff = [{"name": "佐藤 健一", "skill": 0.55, "car": 1, "shift": 0, "sales": 412000}]
	main._goto("office", "")
	await _snap("office", 8)
	(main.page as OfficeScreen)._tabs.current_tab = 1
	(main.page as OfficeScreen)._show.show_car("crown", "black", 3, 3)
	await _snap("cars", 8)
	(main.page as OfficeScreen)._tabs.current_tab = 2
	(main.page as OfficeScreen)._show.show_car("comfort", "yellow_red", 3, 3)
	await _snap("business", 8)
	main._settings()
	await _snap("settings", 4)
	for x in main._ui.get_children():
		if x is SettingsScreen:
			(x as SettingsScreen)._tabs.current_tab = 2
	await _snap("keys", 4)
	for x in main._ui.get_children():
		if x is SettingsScreen:
			x.queue_free()
	var r := ReportScreen.new()
	r.setup({"hours": 9.4, "trips": 14, "km": 182.3, "paid_km": 96.1, "sales": 48600, "wage": 0, "tips": 700, "fuel": 1830, "tolls": 0, "insurance": 1500, "fines": 9000, "staff": [["佐藤 健一", 41200, 14800]], "interest": 0, "suspended": 0})
	main._swap(r)
	await _snap("report", 4)


func _drive() -> void:
	Game.p = Game.fresh("新人司机", args.get("region", "tokyo"))
	Game.p.tutorial = 1
	Game.p.hour = float(args.get("hour", "9"))
	if args.has("car"):
		Game.p.lent.id = args.car
		Game.p.lent.livery = args.get("livery", Catalog.CARS[args.car].livery[0])
	await main.drive(Game.p.region)
	var s := main.shift
	if args.has("rain"):
		s.force_weather = Vector2(1.0, float(args.rain))
		s._sync_sky(true)
	if args.has("ll"):
		var q: PackedStringArray = args.ll.split(",")
		var m := s.city.meta
		var at := Vector3((float(q[0]) - float(m.origin[0])) * float(m.scale[0]), 0, -(float(q[1]) - float(m.origin[1])) * float(m.scale[1]))
		var dir := Vector3(sin(deg_to_rad(float(q[2]))), 0, -cos(deg_to_rad(float(q[2]))))
		var r := s.city.graph.nearest(Vector3(at.x, s.city.ground(at), at.z), 120.0, RoadGraph.MAIN, RoadGraph.INTERNAL | RoadGraph.DECK)
		var w: int = r.e * 2
		if s.city.graph.way_dir(w, r.s).dot(dir) < 0.0 and not s.city.graph.oneway(r.e):
			w += 1
		s.put(w, r.s if w & 1 == 0 else s.city.graph.length(r.e) - r.s)
		s.traffic.clear()
		s.people.clear()
		for i in 600:
			await get_tree().process_frame
			if s.city.has_collision_at(s.car.global_position) and s.city.loaded_near():
				break
	Ride.scale = float(args.get("scale", "1"))
	if args.has("street"):
		s._offer_t = 999.0
		s._hail_t = 0.5
	var b := Bot.new()
	b.process_mode = Node.PROCESS_MODE_PAUSABLE
	add_child(b)
	b.setup(s)
	main.driver.active = false
	main.driver.set_physics_process(false)
	if args.has("nohud"):
		main.hud.visible = false
	var want: PackedStringArray = args.get("at", "time").split(",")
	var cams: PackedStringArray = args.get("cams", "chase").split(",")
	var secs := float(args.get("seconds", "20"))
	get_viewport().disable_3d = true
	var t0 := Time.get_ticks_msec()
	while want.size() and Time.get_ticks_msec() - t0 < int(args.get("wall", "60")) * 1000:
		await get_tree().process_frame
		var hit := ""
		for w in want:
			var ok := false
			match w:
				"time": ok = s._t > secs
				"hail":
					for x in s.hailers:
						var d := x.pos.distance_to(s.car.global_position)
						ok = ok or x.state == Shift.Look.STAND and d < 26.0 and d > 14.0 and s.phase == Shift.Phase.CRUISE and x.fig.arm != 0.0
				"offer": ok = s.offer != null
				"board": ok = s.phase == Shift.Phase.BOARD and s.car.door > 0.8
				"drive": ok = s.phase == Shift.Phase.DRIVE and s.ride.driven > float(args.get("driven", "300")) and s.car.speed > 6.0
				"pay": ok = main.hud._receipt.visible and s.pax != null
			if ok:
				hit = w
				break
		if hit:
			want.remove_at(want.find(hit))
			b.active = false
			for c in cams:
				main.cam.set_mode({"cockpit": 0, "bonnet": 1, "chase": 2, "far": 3}[c])
				get_tree().paused = false
				await _snap("%s_%s" % [hit, c], int(args.get("frames", "9")))
			if args.has("map"):
				main.open_map()
				await _snap("map", 4)
				get_tree().paused = false
			b.active = true
			get_viewport().disable_3d = true
	print("t ", s._t, " phase ", s.phase, " cars ", s.traffic.cars.size(), " people ", s.people.walkers.size(), " left: ", want)
