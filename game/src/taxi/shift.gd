class_name Shift
extends Node3D
## One duty behind the wheel: owns the world, finds passengers and carries them.

enum Phase {CRUISE, TO_PICKUP, WAIT_PAX, BOARD, METER, DRIVE, STOPPED, PAYING, ALIGHT}
enum Look {STAND, COME, INSIDE, LEAVE}

signal said(who: String, line: Dictionary)
signal notice(text: String, tone: String)      # tone: info, good, bad, money
signal offered(ride: Ride)
signal offer_closed
signal receipt(ride: Ride)
signal finished(report: Dictionary)
signal loaded
signal crash(speed: float)

## Somebody waiting at the kerb.
class Hailer:
	var fig: Figure
	var ride: Ride
	var pos := Vector3.ZERO
	var road := Vector3.ZERO
	var state := Look.STAND
	var wait := 0.0
	var passed := false

var city: City
var car: PlayerCar
var traffic: Traffic
var people: People
var loc: Locator
var nav: Nav
var rules: Rules
var meter: Meter
var phase := Phase.CRUISE
var ride: Ride
var offer: Ride
var offer_t := 0.0
var hailers: Array[Hailer] = []
var pax: Figure                 # the passenger being served
var ready_to_drive := false
var queue := -1                 # place in the taxi rank, -1 when not in one
var near_poi := {}              # {k, n} of a usable place next to the car
var busy := ""                  # refuelling, resting ...
var busy_t := 0.0
var worked := 0.0               # duty hours so far
var since_rest := 0.0
var assist_hint := ""
var _tick := 0
var _hail_t := 6.0
var _offer_t := 25.0
var _t := 0.0
var _late := 0.0
var _chat_t := 30.0
var _queue_t := 0.0
var _toll_m := 0.0
var _toll_off := 0.0
var _start_odo := 0.0
var _last_pos := Vector3.ZERO
var _over_warn := false
var _said_near := false
var _no_meter := 0.0
var _pois: Array[Dictionary] = []
var _harsh_t := 0.0
var _rest_warn := false
var _dead := false
var _weather_t := 0.0
var _board_door := Vector3.ZERO
var _ended := false
var force_weather := Vector2(-1, 0)


func start(region: String) -> void:
	Game.begin_shift()
	city = City.new()
	city.view_tiles = Settings.view_tiles
	add_child(city)
	city.load_region(region)
	city.sky.apply_quality(Settings.quality)
	var c := Game.car()
	car = PlayerCar.new()
	add_child(car)
	car.setup(c.id, c.livery, int(c.plate), 0 if not Game.owner() else 3)
	car.fuel = float(c.fuel) * float(car.data.tank)
	car.damage = c.damage
	car.dirt = c.dirt
	car.odo = 0.0
	car.freeze = true
	car.bumped.connect(_bumped)
	loc = Locator.new(city.graph)
	nav = Nav.new(city.graph)
	meter = Meter.new(region)
	meter.ticked.connect(func(_f: int) -> void: Audio.play("fare", -10.0))
	meter.changed.connect(_meter_changed)
	var gar: Dictionary = city.meta.garage
	var w := Locator.way_of(gar)
	put(w, Locator.s_of(city.graph, gar))
	for d: Dictionary in city.meta.dest:
		if d.k in ["fuel", "conveni"]:
			_pois.append({"k": d.k, "n": d.n, "p": city.graph.point(int(d.e), float(d.s))})
	_sync_sky(true)
	Mats.ginkgo_leaf.set_shader_parameter("autumn", _autumn(318, 345))
	Mats.tree_leaf.set_shader_parameter("autumn", _autumn(305, 350) * 0.6)
	get_viewport().disable_3d = true
	var guard := 0
	while not (city.loaded_near() and city.progress() > 0.6) and guard < 6000:
		guard += 1
		await get_tree().process_frame
	city.bulk = false
	get_viewport().disable_3d = false
	traffic = Traffic.new()
	add_child(traffic)
	traffic.setup(city, car)
	traffic.honked.connect(func(at: Vector3) -> void: Audio.play_at("horn", at, -8.0))
	people = People.new()
	add_child(people)
	people.setup(city, traffic, car)
	people.struck.connect(_struck)
	rules = Rules.new(city.graph, car, loc, people)
	rules.violated.connect(_violated)
	rules.warned.connect(func(zh: String, ja: String) -> void:
		notice.emit(Settings.t(zh, ja), "bad")
		Audio.play("warn", -8.0))
	car.freeze = false
	_last_pos = car.position
	_start_odo = car.odo
	meter.set_state(Meter.State.OFF)
	_show_state()
	ready_to_drive = true
	loaded.emit()


static func _autumn(a: float, b: float) -> float:
	var d := float(Game.day_of_year())
	return smoothstep(a - 12.0, a + 8.0, d) if d < b + 25.0 else 1.0


func _exit_tree() -> void:
	if nav:
		nav.wait()


## Puts the car on the left lane of a way.
func put(w: int, s: float) -> void:
	var g := city.graph
	var o := maxf(g.lane_offset(w, 0), 0.0)
	var p := g.way_point(w, s) + RoadGraph.left_of(g.way_dir(w, s)) * o
	car.place(p, g.way_dir(w, s))
	city.focus = p
	loc.update(p, car.forward())


# ------------------------------------------------------------------- clock
func _process(dt: float) -> void:
	if not ready_to_drive:
		return
	city.focus = car.global_position
	_weather_t -= dt
	if _weather_t <= 0.0:
		_weather_t = 1.0
		_sync_sky(false)
	city.sky.hour = Game.p.hour
	var cam := get_viewport().get_camera_3d()
	city.sky.step(dt, cam.global_position if cam else car.global_position)


func _sync_sky(instant: bool) -> void:
	var w := Game.weather(Game.p.day, Game.p.hour)
	if force_weather.x >= 0.0:
		w = force_weather
	city.sky.hour = Game.p.hour
	city.sky.day_of_year = Game.day_of_year()
	city.sky.set_weather(w.x, w.y, instant)
	car.grip = lerpf(1.0, 0.74, city.sky.wet)
	if traffic:
		var h: float = Game.p.hour
		traffic.density = clampf(People.bustle(h) * 0.75 + 0.30, 0.25, 1.0)
		people.amount = 1.0
		rules.night = city.sky.night


func hour() -> float:
	return Game.p.hour


func _physics_process(dt: float) -> void:
	if not ready_to_drive:
		return
	_t += dt
	_tick += 1
	Signals.time += dt
	var h := dt * Settings.time_scale / 3600.0
	Game.advance(h)
	worked += h
	since_rest += h
	var ds := absf(car.speed) * dt
	Game.today.km += ds / 1000.0
	car.dirt = minf(car.dirt + ds * (0.00006 if city.sky.wet > 0.3 else 0.000012), 1.0)
	if _tick % 4 == 0:
		loc.update(car.global_position, car.forward())
		rules.step(dt * 4.0)
		nav.update(loc, dt * 4.0)
	meter.run(ds, dt, absf(car.speed) * 3.6, Game.p.hour, loc.expressway())
	_toll(ds, dt)
	_work(dt)
	if ride and phase in [Phase.METER, Phase.DRIVE, Phase.STOPPED]:
		_carry(dt, ds)
	match phase:
		Phase.CRUISE: _cruise(dt)
		Phase.TO_PICKUP, Phase.WAIT_PAX: _pickup(dt)
		Phase.BOARD: _board(dt)
		Phase.METER, Phase.DRIVE: _drive(dt, ds)
		Phase.PAYING, Phase.ALIGHT: _alight(dt)
	if offer:
		offer_t -= dt
		if offer_t <= 0.0:
			reject()
	_hailers(dt)
	if car.global_position.y < city.ground(car.global_position) - 6.0 and city.has_collision_at(car.global_position):
		tow(false)


func stopped() -> bool:
	return absf(car.speed) < 0.35


# ---------------------------------------------------------- finding customers
func _demand() -> float:
	var h: float = Game.p.hour
	var late := 1.6 if h >= 22.0 or h < 2.0 else 1.0
	return (0.25 + 1.1 * people.place) * (0.35 + 0.75 * People.bustle(h)) * (1.0 + 1.3 * city.sky.rain_now) * late


func _cruise(dt: float) -> void:
	if meter.state != Meter.State.VACANT:
		queue = -1
		return
	_hail_t -= dt * _demand()
	if _hail_t <= 0.0:
		_hail_t = randf_range(9.0, 24.0) if _spawn_hailer() else 1.0
	if offer == null:
		_offer_t -= dt * (0.5 + 0.5 * _demand())
		if _offer_t <= 0.0:
			_offer_t = randf_range(35.0, 80.0)
			_make_offer()
	# a hand goes up: stopping next to somebody starts boarding
	if stopped():
		for x in hailers:
			if x.state == Look.STAND and x.ride and x.pos.distance_to(_door_point()) < 13.0:
				_take(x)
				return
	_rank(dt)


## Walks the road ahead of the car to find a kerb where somebody could wait.
func _spawn_hailer() -> bool:
	if hailers.size() >= 3 or loc.way < 0 or not loc.on_road or absf(car.speed) < 1.0:
		return false
	var g := city.graph
	var w := loc.way
	var d := randf_range(75.0, 170.0)
	var s := loc.s
	for _i in 6:
		var room := g.stop_line(w) - 9.0 - s
		if d < room:
			s += d
			break
		d -= maxf(g.length(w >> 1) - s, 0.0)
		var pick := -1
		for x in LanePath.exits(g, w):
			if g.turn(w, x) == RoadGraph.STRAIGHT and (pick < 0 or g.cls(x >> 1) < g.cls(pick >> 1)):
				pick = x
		if pick < 0:
			return false
		w = pick
		s = g.trim_start(w) + 4.0
		if d < 0.0:
			break
	var e := w >> 1
	if g.cls(e) == RoadGraph.MOTORWAY or g.deck(e) or g.internal(e) or g.flags(e) & RoadGraph.LINK or s < g.trim_start(w) + 3.0 or s > g.stop_line(w) - 7.0:
		return false
	var road := g.way_point(w, s)
	if road.distance_to(car.global_position) < 48.0:
		return false
	var l := RoadGraph.left_of(g.way_dir(w, s))
	var x := Hailer.new()
	x.ride = Ride.create(city, road, "street", Game.p.hour)
	x.pos = road + l * (g.kerb(w) + (0.75 if g.sidewalk(e) > 0.8 else -0.4)) + Vector3(0, 0.15 if g.sidewalk(e) > 0.8 else 0.0, 0)
	x.road = road
	_figure(x)
	x.wait = randf_range(35.0, 80.0)
	hailers.append(x)
	return true


func _figure(x: Hailer) -> void:
	x.fig = Figure.new().make(x.ride.figure, x.ride.look)
	x.ride.look = x.fig.get_instance_shader_parameter("look")
	x.fig.position = x.pos
	x.fig.face(x.road - x.pos)
	x.fig.set_pose(randf() * TAU, 0.0)
	add_child(x.fig)
	_bring(x.ride, x.pos, x.road - x.pos)


## Companions wait beside the passenger.
func _bring(r: Ride, at: Vector3, dir: Vector3) -> void:
	var side := dir.normalized().rotated(Vector3.UP, PI / 2)
	for i in r.seats - 1:
		var m := Figure.new().make()
		m.position = at + side * (0.75 * (i + 1)) - dir.normalized() * randf_range(0.0, 0.4)
		m.face(dir)
		m.set_pose(randf() * TAU, 0.0)
		add_child(m)
		r.mates.append(m)


## The figure walks off along the pavement and disappears out of sight.
func _send_off(f: Figure) -> void:
	var x := Hailer.new()
	x.fig = f
	x.pos = f.position
	x.road = car.global_position
	x.state = Look.LEAVE
	hailers.append(x)


func _part(r: Ride) -> void:
	for m in r.mates:
		_send_off(m)
	r.mates.clear()


func _hailers(dt: float) -> void:
	for i in range(hailers.size() - 1, -1, -1):
		var x := hailers[i]
		var r := x.fig.position - car.global_position
		var d := r.length()
		if x.state == Look.STAND:
			x.wait -= dt
			var see := d < 95.0 and r.dot(car.forward()) > -6.0 and meter.state == Meter.State.VACANT
			var want := x.fig.hail_side() if see else 0.0
			x.fig.set_pose(x.fig.phase, 0.0, move_toward(x.fig.arm, want, dt * 2.4))
			if see:
				x.fig.face(-r.lerp(x.pos - x.road, 0.4), dt * 3.0)
			if r.dot(car.forward()) < -9.0 and not x.passed and d < 60.0:
				x.passed = true
				if meter.state == Meter.State.VACANT and d < 16.0 and absf(car.speed) < 3.0:
					said.emit(x.ride.type_name(), Talk.say("refuse"))
			if x.passed or x.wait <= 0.0 or phase != Phase.CRUISE:
				x.state = Look.LEAVE
				_part(x.ride)
		elif x.state == Look.LEAVE:
			var away := (x.pos - x.road).normalized()
			away = away.rotated(Vector3.UP, PI * 0.42)
			x.fig.set_pose(x.fig.phase, x.fig.stride, move_toward(x.fig.arm, 0.0, dt * 3.0))
			x.fig.walk_to(x.fig.position + away * 2.0, dt)
			x.wait -= dt
			if d > 90.0 or x.wait < -25.0:
				x.fig.queue_free()
				hailers.remove_at(i)


func _rank(dt: float) -> void:
	var near := {}
	if stopped():
		for st: Dictionary in city.meta.stands:
			if not st.has("p"):
				st.p = city.graph.point(int(st.e), float(st.s))
			if (st.p as Vector3).distance_squared_to(car.global_position) < 30.0 * 30.0:
				near = st
				break
	if near.is_empty():
		queue = -1
		return
	if queue < 0:
		var b := People.bustle(Game.p.hour)
		queue = randi_range(1, 3 + int(3.0 * (1.0 - b)))
		_queue_t = randf_range(6.0, 14.0)
		notice.emit(Settings.t("进入%s出租车候客点，前面还有 %d 辆" % [near.n, queue], "%s のりば、前に %d 台" % [near.n, queue]), "info")
	_queue_t -= dt * (0.6 + _demand() * 0.4)
	if _queue_t > 0.0:
		return
	_queue_t = randf_range(6.0, 16.0)
	queue -= 1
	if queue <= 0:
		queue = -1
		var x := Hailer.new()
		x.ride = Ride.create(city, car.global_position, "stand", Game.p.hour)
		var l := RoadGraph.left_of(car.forward())
		x.pos = car.global_position + l * 5.5 - car.forward() * 4.0
		x.road = car.global_position
		_figure(x)
		hailers.append(x)
		_take(x)


func _make_offer() -> void:
	var g := city.graph
	var at := {}
	for _i in 40:
		var d: Dictionary = city.meta.dest[randi() % city.meta.dest.size()]
		if d.k == "fuel" or Ride.taste(d.k, Game.p.hour, false) < 0.3 or g.deck(int(d.e)) or g.cls(int(d.e)) == RoadGraph.MOTORWAY:
			continue
		var m := g.point(int(d.e), float(d.s)).distance_to(car.global_position)
		if m > 180.0 and m < 1300.0:
			at = d
			break
	if at.is_empty():
		return
	var r := Ride.create(city, g.point(int(at.e), float(at.s)), "app" if randf() < 0.8 or Game.rank() == 0 else "radio", Game.p.hour)
	r.from = at
	r.from_way = Locator.way_of(at)
	r.from_s = Locator.s_of(g, at)
	r.from_name = at.n
	r.pickup_m = g.point(int(at.e), float(at.s)).distance_to(car.global_position) * 1.35
	r.due = r.pickup_m / 4.2 + 100.0
	offer = r
	offer_t = 15.0
	Audio.play("ring", -4.0)
	Controls.rumble(0.3, 0.0, 0.25)
	offered.emit(r)


func accept() -> void:
	if offer == null or phase != Phase.CRUISE:
		return
	ride = offer
	offer = null
	offer_closed.emit()
	phase = Phase.TO_PICKUP
	_late = 0.0
	pax = null
	meter.set_state(Meter.State.PICKUP if ride.source == "app" else Meter.State.RESERVED)
	nav.avoid_toll = true
	nav.set_target(ride.from_way, ride.from_s, ride.from_name)
	Audio.play("success", -8.0)
	notice.emit(Settings.t("已接单，请前往 ", "受注しました。お迎え先: ") + ride.from_name, "good")


func reject() -> void:
	if offer:
		offer = null
		offer_closed.emit()
		return
	if phase in [Phase.TO_PICKUP, Phase.WAIT_PAX] and ride:
		Game.p.ratings.append(2.0)
		notice.emit(Settings.t("已取消订单，评分受到影响", "配車をキャンセルしました。評価が下がります"), "bad")
		_drop_ride()


func _drop_ride() -> void:
	if pax and is_instance_valid(pax):
		_send_off(pax)
	if ride:
		_part(ride)
	pax = null
	ride = null
	nav.clear()
	phase = Phase.CRUISE
	meter.set_state(Meter.State.VACANT)


# ----------------------------------------------------------------- boarding
func _pickup(dt: float) -> void:
	ride.due -= dt
	var d := nav.target.distance_to(car.global_position)
	if ride.due < -150.0:
		said.emit(ride.name, Talk.say("leave"))
		Game.p.ratings.append(1.5)
		notice.emit(Settings.t("乘客等太久，订单已取消", "お客様がキャンセルしました"), "bad")
		_drop_ride()
		return
	if pax == null and d < 130.0 and city.has_collision_at(nav.target):
		var g := city.graph
		var w := ride.from_way
		var l := RoadGraph.left_of(g.way_dir(w, ride.from_s))
		pax = Figure.new().make(ride.figure, ride.look)
		ride.look = pax.get_instance_shader_parameter("look")
		pax.position = g.way_point(w, ride.from_s) + l * (g.kerb(w) + (0.8 if g.sidewalk(w >> 1) > 0.8 else -0.4)) + Vector3(0, 0.15 if g.sidewalk(w >> 1) > 0.8 else 0.0, 0)
		pax.face(-l)
		add_child(pax)
		_bring(ride, pax.position, -l)
		pax.visible = randf() < 0.7
		for m in ride.mates:
			m.visible = pax.visible
		_late = 0.0 if pax.visible else randf_range(8.0, 28.0)
	if pax and pax.visible and phase == Phase.TO_PICKUP:
		pax.set_pose(pax.phase, 0.0, move_toward(pax.arm, pax.hail_side() * (0.9 if d < 45.0 else 0.0), dt * 2.0))
	if d < 24.0 and stopped() and pax:
		if phase == Phase.TO_PICKUP:
			phase = Phase.WAIT_PAX
			if not pax.visible:
				notice.emit(Settings.t("已到达上车点，等待乘客", "お迎え先に到着。お客様を待っています"), "info")
		if not pax.visible:
			_late -= dt
			if _late <= 0.0:
				pax.visible = true
				for m in ride.mates:
					m.visible = true
		else:
			_begin_board()
	elif phase == Phase.WAIT_PAX and d > 40.0:
		phase = Phase.TO_PICKUP


func _take(x: Hailer) -> void:
	hailers.erase(x)
	ride = x.ride
	pax = x.fig
	if offer:
		reject()
	_begin_board()


func _begin_board() -> void:
	phase = Phase.BOARD
	queue = -1
	nav.clear()
	if Settings.auto_door:
		car.door_open = true
		Audio.play("door_slide" if car.spec.door == "slide" else "door_open", -6.0)


## Outside the rear left door.
func _door_point() -> Vector3:
	return car.global_transform * Vector3(-car.spec.width * 0.5 - 0.5, 0.0, car.spec.eye[2] + 0.95)


func seat_transform() -> Transform3D:
	var y: float = car.spec.eye[1]
	return Transform3D(Basis(), Vector3(-0.36, y - 1.50, car.spec.eye[2] + 1.02))


func _seat(f: Figure, side: float) -> void:
	f.reparent(car, false)
	f.transform = seat_transform()
	f.position.x = 0.36 * side
	f.set_pose(0.0, 0.0, 0.0, 1.0)


func _board(dt: float) -> void:
	var q := _door_point()
	q.y = car.global_position.y
	if pax.position.distance_to(q) > 22.0:
		said.emit(ride.type_name(), Talk.say("refuse"))
		Game.p.ratings.append(2.0)
		_drop_ride()
		return
	if not stopped():
		return
	if Settings.auto_door:
		car.door_open = true
	if car.door < 0.9 and pax.position.distance_to(q) < 1.6:
		assist_hint = "door_open"
		pax.set_pose(pax.phase, 0.0, move_toward(pax.arm, 0.0, dt * 3.0))
		return
	assist_hint = ""
	pax.arm = move_toward(pax.arm, 0.0, dt * 2.0)
	# the others get in first and slide across
	var out := RoadGraph.left_of(car.forward())
	var turn_ := 0
	for i in ride.mates.size():
		var m := ride.mates[i]
		if m.get_parent() == car:
			continue
		if m.walk_to(q + out * (0.8 * turn_), dt, 1.7) and turn_ == 0:
			_seat(m, 1.0 if i == 0 else 0.0)
		turn_ += 1
	if turn_:
		pax.walk_to(q + out * (0.8 * turn_), dt, 1.5)
		return
	if not pax.walk_to(q, dt, 1.15 if ride.type == "elder" else 1.7):
		return
	_seat(pax, -1.0)
	car.load_kg = 62.0 * ride.seats
	phase = Phase.METER
	_no_meter = 0.0
	_chat_t = randf_range(18.0, 40.0)
	_said_near = false
	_harsh_t = 0.0
	rules.count = 0
	said.emit(_who(), Talk.say(ride.greet_key(), ride.dest_name, ride.name))
	nav.avoid_toll = ride.direct < 7500.0 or randf() < 0.5
	nav.set_target(ride.dest_way, ride.dest_s, ride.dest_name)
	if Settings.auto_door:
		_close_later()
	if Settings.auto_meter:
		get_tree().create_timer(1.6).timeout.connect(func() -> void:
			if phase == Phase.METER:
				start_meter())


func _close_later() -> void:
	await get_tree().create_timer(0.9).timeout
	# the next passenger may already be on the way in
	if is_instance_valid(car) and car.door_open and phase not in [Phase.BOARD, Phase.ALIGHT]:
		car.door_open = false
		Audio.play("door_slide" if car.spec.door == "slide" else "door_shut", -5.0)


func _who() -> String:
	return ride.name + Settings.t("（%s）" % ride.type_name(), " 様") if ride.source in ["app", "radio"] else ride.type_name()


func start_meter() -> void:
	meter.extras = {}
	if ride.source == "app":
		meter.extras[Settings.t("迎车费", "迎車料金")] = int(meter.tariff.pickup_yen)
	elif ride.source == "radio":
		meter.extras[Settings.t("预约费", "予約料金")] = int(meter.tariff.reserve_yen)
	meter.set_state(Meter.State.HIRED)
	phase = Phase.DRIVE
	assist_hint = ""
	Audio.play("beep", -6.0)


# ------------------------------------------------------------------ the trip
func _carry(dt: float, ds: float) -> void:
	ride.time += dt
	ride.driven += ds
	if ride.planned == 0.0 and nav.length > 0.0:
		ride.planned = nav.length
	if ride.feel(car.accel, car.jerk, dt, car.data.comfort) and _t - _harsh_t > 9.0:
		_harsh_t = _t
		said.emit(_who(), Talk.say("harsh"))


func _drive(dt: float, ds: float) -> void:
	var d := nav.target.distance_to(car.global_position)
	if phase == Phase.METER:
		assist_hint = "meter"
		_no_meter += ds
		if _no_meter > 60.0:
			_no_meter = -400.0
			ride.note("meter", -0.3)
			said.emit(_who(), Talk.say("meter"))
	_chat_t -= dt
	if _chat_t <= 0.0:
		_chat_t = randf_range(45.0, 110.0)
		var k := "chat"
		if ride.discomfort < 0.2 and ride.driven > 900.0 and randf() < 0.35:
			k = "smooth"
		elif city.sky.rain_now > 0.2 and randf() < 0.5:
			k = "chat_rain"
		elif city.sky.night > 0.6 and randf() < 0.5:
			k = "chat_night"
		if ride.planned > 0.0 and ride.driven > ride.planned * 1.3 and d > 500.0:
			k = "detour"
		said.emit(_who(), Talk.say(k))
	if not _said_near and nav.left < 130.0 and nav.left > 0.0 and d < 160.0:
		_said_near = true
		said.emit(_who(), Talk.say("near"))
	if phase == Phase.DRIVE and stopped() and _at_goal(d):
		phase = Phase.STOPPED
		said.emit(_who(), Talk.say("here"))
		assist_hint = "pay"
		if Settings.auto_meter:
			get_tree().create_timer(1.2).timeout.connect(func() -> void:
				if phase == Phase.STOPPED:
					finish_meter())


func _at_goal(d: float) -> bool:
	return d < 26.0 or loc.way >> 1 == ride.dest_way >> 1 and d < 34.0


func finish_meter() -> void:
	meter.set_state(Meter.State.PAY)
	phase = Phase.PAYING
	_no_meter = 0.0
	assist_hint = ""
	ride.fare = meter.total()
	ride.settle(car.data.comfort, car.dirt, maxf(-ride.due, 0.0) if ride.source in ["app", "radio"] else 0.0)
	if ride.pay == "cash" and ride.stars >= 4.4 and randf() < 0.35:
		ride.tip = 100 - ride.fare % 100 if ride.fare % 100 else [100, 200, 300, 500][randi() % 4]
	said.emit(_who(), Talk.say(ride.pay))
	Audio.play("beep", -6.0)


func _out(f: Figure) -> void:
	f.reparent(self, false)
	f.global_transform = Transform3D(Basis(), _door_point())
	f.set_pose(0.0, 0.0)


func _alight(dt: float) -> void:
	_no_meter += dt
	if phase == Phase.PAYING:
		if _no_meter < 1.8:
			return
		if not ride.has_meta("paid"):
			ride.set_meta("paid", true)
			_settle()
		if _no_meter < 3.0:
			return
		if Settings.auto_door and not car.door_open:
			car.door_open = true
			Audio.play("door_slide" if car.spec.door == "slide" else "door_open", -6.0)
		if not car.door_open:
			assist_hint = "door_open"
		if car.door < 0.92 or not stopped():
			return
		assist_hint = ""
		_out(pax)
		phase = Phase.ALIGHT
		_no_meter = 0.0
		car.load_kg = 0.0
		var l := RoadGraph.left_of(car.forward())
		_board_door = pax.position + l * 3.4 + car.forward() * randf_range(-2.0, 3.0) + Vector3(0, 0.15, 0)
	elif phase == Phase.ALIGHT:
		pax.walk_to(_board_door, dt, 1.4)
		if ride.mates.size() and _no_meter > 1.1:
			_no_meter = 0.0
			var m: Figure = ride.mates.pop_back()
			_out(m)
			_send_off(m)
		if ride.mates.is_empty() and _no_meter > 2.2:
			if Settings.auto_door:
				_close_later()
			_send_off(pax)
			pax = null
			ride = null
			nav.clear()
			phase = Phase.CRUISE
			_hail_t = randf_range(8.0, 18.0)
			_offer_t = minf(_offer_t, randf_range(15.0, 40.0))
			meter.set_state(Meter.State.VACANT)
			Game.save()


func _settle() -> void:
	var g := Game
	var yen := ride.fare
	g.add_trip(yen, ride.driven / 1000.0, ride.stars)
	if g.owner():
		var fee := int(yen * {"cash": 0.0, "card": 0.032, "ic": 0.032, "qr": 0.0198, "app": 0.10}[ride.pay])
		g.pay(yen - fee, Settings.t("车费", "運賃"))
		ride.set_meta("fee", fee)
	else:
		g.money_changed.emit(yen, Settings.t("营业额", "営収"))
	if ride.tip:
		g.pay(ride.tip, Settings.t("小费", "心付け"))
		g.today.tips += ride.tip
		said.emit(_who(), Talk.say("keep"))
	else:
		said.emit(_who(), Talk.say("bye_good" if ride.stars >= 4.6 else ("bye" if ride.stars >= 3.0 else "bye_bad")))
	if ride.source == "app":
		var n: int = g.today.get("app", 0) + 1
		g.today.app = n
		var i: int = g.today.quest.find(n)
		if i >= 0:
			g.pay(g.today.quest_yen[i], Settings.t("平台奖励", "アプリ報奨金"))
			notice.emit(Settings.t("完成 %d 单网约车，奖励 ¥%d" % [n, g.today.quest_yen[i]], "アプリ配車 %d 回達成 +¥%d" % [n, g.today.quest_yen[i]]), "money")
	Audio.play("printer", -8.0)
	Audio.play("coins" if ride.pay == "cash" else "success", -9.0)
	receipt.emit(ride)


# ------------------------------------------------------------------ incidents
func _violated(kind: String, caught: bool) -> void:
	var r: Dictionary = Rules.table()[kind]
	if ride and phase >= Phase.METER:
		var k := "signal" if kind == "signal" else ("fast" if kind.begins_with("speed") else "")
		ride.note("danger", -0.8 if kind == "signal" else -0.4)
		if k:
			said.emit(_who(), Talk.say(k))
	if caught and Settings.fines:
		Game.fine(int(r.yen), int(r.pts))
		Audio.play("warn", -4.0)
		notice.emit(Settings.t("违章：%s　罚款 ¥%s　扣 %d 分" % [r.zh, comma(r.yen), r.pts], "%s　反則金 ¥%s　%d点" % [r.ja, comma(r.yen), r.pts]), "bad")
	else:
		notice.emit(Settings.t("危险驾驶：%s（未被查处）" % r.zh, "危険運転: %s（検挙なし）" % r.ja), "bad")


func _bumped(v: float, what: Node) -> void:
	Audio.play("crash", linear_to_db(clampf(v / 9.0, 0.08, 1.0)))
	Controls.rumble(0.6, clampf(v / 6.0, 0.3, 1.0), 0.35)
	crash.emit(v)
	var other := what as NpcCar
	# hit while standing still or from behind: the other driver pays
	var fault := other == null or absf(car.speed) > 0.8 and (other.global_position - car.global_position).dot(car.forward()) > -1.0
	if ride and phase >= Phase.METER and v > 1.2 and fault:
		ride.note("crash", -clampf(v * 0.25, 0.4, 2.5))
		said.emit(_who(), Talk.say("crash"))
	if other and v > 1.5 and not fault:
		notice.emit(Settings.t("被其他车辆碰撞，由对方承担责任", "追突されました。相手側の負担です"), "info")
	elif other and v > 1.5:
		var yen := 30000 if Game.owner() else 10000
		Game.pay(-yen, Settings.t("事故免赔额", "事故免責負担金"))
		notice.emit(Settings.t("与其他车辆碰撞，免赔额 ¥%s" % comma(yen), "物損事故　免責負担 ¥%s" % comma(yen)), "bad")


func _struck(_v: float) -> void:
	Audio.play("crash", -10.0)
	rules.report("accident", 60.0)


func _toll(ds: float, dt: float) -> void:
	if loc.expressway() and loc.on_road:
		_toll_m += ds
		_toll_off = 0.0
		return
	if _toll_m <= 0.0:
		return
	_toll_off += dt
	if _toll_off < 3.0:
		return
	if _toll_m > 250.0:
		var yen := Meter.toll(city.region, _toll_m)
		var name: String = meter.tariff.toll.name
		if meter.state == Meter.State.HIRED:
			var k := Settings.t("高速费", "高速料金")
			meter.extras[k] = meter.extras.get(k, 0) + yen
			notice.emit("ETC  %s ¥%s " % [name, comma(yen)] + Settings.t("（计入乘客车费）", "（お客様負担）"), "info")
		else:
			if Game.owner():
				Game.pay(-yen, name)
				Game.today.tolls += yen
			notice.emit("ETC  %s ¥%s" % [name, comma(yen)], "info")
		Audio.play("beep", -6.0)
	_toll_m = 0.0


# ---------------------------------------------------------- places and chores
func _work(dt: float) -> void:
	if busy:
		busy_t -= dt
		if busy == "fuel":
			car.fuel = minf(car.fuel + car.data.tank * dt / 9.0, car.data.tank)
		if busy_t <= 0.0:
			_done()
		return
	if _tick % 30 == 0:
		near_poi = {}
		if stopped() and phase == Phase.CRUISE:
			var o := car.global_position
			for q in _pois:
				if (q.p as Vector3).distance_squared_to(o) < 28.0 * 28.0:
					near_poi = q
					break
			if city.graph.point(int(city.meta.garage.e), float(city.meta.garage.s)).distance_to(o) < 32.0 and worked > 0.05:
				near_poi = {"k": "garage", "n": city.meta.garage.n}
	if car.fuel <= 0.0 and not _dead:
		_dead = true
		notice.emit(Settings.t("燃料耗尽！按 %s 呼叫道路救援" % Controls.glyph("reset_car"), "燃料切れです。%s でロードサービスを呼んでください" % Controls.glyph("reset_car")), "bad")
	if since_rest > 4.0 and not _rest_warn:
		_rest_warn = true
		notice.emit(Settings.t("已连续驾驶 4 小时，请到便利店休息 30 分钟", "連続運転4時間です。コンビニで30分休憩してください"), "bad")
	if worked > 19.0 and not _over_warn:
		_over_warn = true
		notice.emit(Settings.t("临近法定最长出勤时间，请回营业所收车", "拘束時間の上限が近づいています。帰庫してください"), "bad")


func tired() -> float:
	return clampf((since_rest - 4.0) / 2.5, 0.0, 1.0)


## The multi-purpose button.
func interact() -> void:
	if offer:
		accept()
		return
	if busy or near_poi.is_empty() or not stopped():
		return
	match near_poi.k:
		"fuel":
			if car.fuel > car.data.tank * 0.97:
				notice.emit(Settings.t("油箱已满", "満タンです"), "info")
				return
			busy = "fuel"
			busy_t = 9.0 * (1.0 - car.fuel / car.data.tank)
			set_meta("fuel0", car.fuel)
		"conveni":
			busy = "rest"
			busy_t = 4.0
		"garage":
			end()


func _done() -> void:
	if busy == "fuel":
		var l: float = car.fuel - float(get_meta("fuel0"))
		var yen := int(l * Catalog.FUEL_PRICE[car.data.fuel])
		if Game.owner():
			Game.pay(-yen, Settings.t("燃料费", "燃料代"))
			Game.today.fuel += yen
		_dead = false
		notice.emit(Settings.t("加注 %.1f L　¥%s%s" % [l, comma(yen), "" if Game.owner() else "（公司负担）"], "給油 %.1f L　¥%s%s" % [l, comma(yen), "" if Game.owner() else "（会社負担）"]), "money")
	elif busy == "rest":
		Game.advance(0.5)
		worked += 0.5
		since_rest = 0.0
		_rest_warn = false
		Game.pay(-560, Settings.t("便利店", "コンビニ"))
		notice.emit(Settings.t("休息了 30 分钟，饭团和茶 ¥560", "30分休憩。おにぎりとお茶 ¥560"), "good")
	busy = ""


## Meter button: does what makes sense in the current phase.
func press_meter() -> void:
	match phase:
		Phase.METER: start_meter()
		Phase.STOPPED: finish_meter()
		Phase.DRIVE:
			if stopped() and nav.target.distance_to(car.global_position) < 80.0:
				ride.note("place", -0.3)
				finish_meter()
			else:
				notice.emit(Settings.t("还没到目的地", "まだ目的地ではありません"), "info")
		Phase.CRUISE:
			toggle_duty()


func toggle_duty() -> void:
	if phase != Phase.CRUISE:
		return
	meter.set_state(Meter.State.OFF if meter.state == Meter.State.VACANT else Meter.State.VACANT)
	Audio.play("beep", -8.0)
	if meter.state == Meter.State.OFF and offer:
		reject()


func press_door() -> void:
	if absf(car.speed) > 1.4:
		return
	car.door_open = not car.door_open
	Audio.play("door_slide" if car.spec.door == "slide" else ("door_open" if car.door_open else "door_shut"), -5.0)


func _meter_changed(_s: int) -> void:
	_show_state()


func _show_state() -> void:
	var s := meter.state
	var cell: int = [0, 1, 2, 3, 4, 6][s]
	if s == Meter.State.HIRED and Meter.is_night(meter.tariff, Game.p.hour):
		cell = 5
	car.car.set_sign(cell)
	car.car.set_andon(s == Meter.State.VACANT)
	Controls.light([Color(1.0, 0.08, 0.02), Color(0.05, 0.9, 0.15), Color(0.05, 0.25, 1.0), Color(0.25, 0.25, 0.3), Color(1.0, 0.6, 0.05), Color(0.5, 0.1, 1.0)][s])


## Recovery: back onto the nearest road.
func tow(charge := true) -> void:
	var r := city.graph.nearest(Vector3(car.position.x, city.ground(car.position), car.position.z), 200.0, RoadGraph.MAIN, RoadGraph.INTERNAL | RoadGraph.DECK)
	if r.is_empty():
		return
	var w: int = r.e * 2
	if not city.graph.oneway(r.e) and city.graph.way_dir(w, r.s).dot(car.forward()) < 0.0:
		w += 1
	put(w, r.s if w & 1 == 0 else city.graph.length(r.e) - float(r.s))
	if charge:
		if car.fuel <= 0.0:
			car.fuel = 10.0
			_dead = false
		Game.pay(-13000, Settings.t("道路救援", "ロードサービス"))
		notice.emit(Settings.t("道路救援 ¥13,000", "ロードサービス ¥13,000"), "money")


func end() -> void:
	if _ended:
		return
	_ended = true
	ready_to_drive = false
	var c := Game.car()
	c.fuel = car.fuel / float(car.data.tank)
	c.damage = car.damage
	c.dirt = car.dirt
	c.odo += car.odo / 1000.0
	if not Game.owner():        # the depot refuels, washes and repairs its cars
		c.fuel = 1.0
		c.damage = 0.0
		c.dirt = 0.05
	finished.emit(Game.end_shift(worked))


static func comma(n: Variant) -> String:
	var s := str(absi(int(n)))
	var out := ""
	while s.length() > 3:
		out = "," + s.right(3) + out
		s = s.left(s.length() - 3)
	return ("-" if int(n) < 0 else "") + s + out
