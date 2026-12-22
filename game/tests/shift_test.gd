extends Node
## Goes through every kind of job without driving: -- shift_test region
var s: Shift
var bad := 0


func ok(c: bool, what: String) -> void:
	print("  ", "ok    " if c else "FAIL  ", what)
	if not c:
		bad += 1


func until(f: Callable, secs: float) -> bool:
	var t := s._t
	while s._t - t < secs:
		await get_tree().physics_frame
		if f.call():
			return true
	return false


## Puts the car down at a place and waits for the ground to load.
func go(w: int, at: float) -> void:
	s.put(w, maxf(at, 1.0))
	s.car.throttle = 0.0
	s.car.brake = 1.0
	await until(func() -> bool: return s.car.freeze == false and absf(s.car.speed) < 0.2 and s.city.has_collision_at(s.car.global_position), 12.0)


func ride_out(label: String) -> void:
	var P := Shift.Phase
	ok(await until(func() -> bool: return s.phase == P.METER, 40.0), label + ": passenger seated, party of %d" % (s.ride.seats if s.ride else -1))
	if s.phase != P.METER:
		print("     phase %s door %.2f open %s speed %.3f stopped %s pax %s car %s door at %s y ground %.2f way %d" % [P.keys()[s.phase], s.car.door, s.car.door_open, s.car.speed, s.stopped(),
			s.pax.position if s.pax else null, s.car.global_position, s._door_point(), s.city.ground(s.car.global_position), s.loc.way])
		return
	ok(s.car.car.get_child_count() >= 0 and s.pax.get_parent() == s.car, label + ": figure sits in the car")
	s.press_meter()
	ok(s.phase == P.DRIVE and s.meter.state == Meter.State.HIRED, label + ": meter running")
	var r := s.ride
	await until(func() -> bool: return s.nav.active and not s.nav.ways.is_empty(), 8.0)
	ok(not s.nav.ways.is_empty(), label + ": route %.0f m to %s" % [s.nav.length, r.dest_name])
	# let the distance count without driving it
	s.meter.add(r.planned if r.planned > 0.0 else 2000.0, 0.0) if s.meter.has_method("add") else null
	var cash: int = Game.p.cash
	var sales: int = Game.today.sales
	await go(r.dest_way, r.dest_s)
	ok(await until(func() -> bool: return s.phase == P.STOPPED, 8.0), label + ": arrived")
	s.press_meter()
	ok(await until(func() -> bool: return s.phase == P.CRUISE, 30.0), label + ": paid and left")
	ok(Game.today.sales > sales, label + ": sales +%d, cash %+d, stars %.1f" % [Game.today.sales - sales, Game.p.cash - cash, r.stars])


func run(a: PackedStringArray) -> int:
	var region := a[0] if a.size() else "tokyo"
	Game.file = "user://shift_test.json"
	Game.p = Game.fresh("Test", region)
	Game.p.hour = 10.0
	Settings.auto_door = true
	Settings.auto_meter = false
	s = Shift.new()
	add_child(s)
	await s.start(region)
	var P := Shift.Phase
	if s.meter.state == Meter.State.OFF:
		s.press_meter()
	s._hail_t = 1e6
	s._offer_t = 1e6
	# app job
	for i in 20:
		s._make_offer()
		if s.offer:
			break
	ok(s.offer != null, "app: offer from " + (s.offer.from_name if s.offer else "-"))
	s.accept()
	ok(s.phase == P.TO_PICKUP and s.meter.state in [Meter.State.PICKUP, Meter.State.RESERVED], "app: accepted")
	await go(s.ride.from_way, s.ride.from_s)
	await ride_out("app")
	# street
	s._hail_t = 1e6
	s._offer_t = 1e6
	var x: Shift.Hailer = null
	var spot := 0
	for i in 1200:
		if i % 150 == 0:              # not every street has room for somebody to wait
			var b: Dictionary = s.city.meta.stands[spot]
			spot += 1
			s.put(Locator.way_of(b), Locator.s_of(s.city.graph, b))
		s.car.linear_velocity = s.car.forward() * 4.0
		if s._spawn_hailer():
			x = s.hailers[-1]
			break
		await get_tree().physics_frame
	ok(x != null, "street: somebody waits")
	if x:
		var n := s.city.graph.nearest(x.road, 20.0)
		var w: int = n.e * 2
		if s.city.graph.left_of(s.city.graph.way_dir(w, n.s)).dot(x.pos - x.road) < 0.0:
			w += 1
		await go(w, n.s if w & 1 == 0 else s.city.graph.length(n.e) - n.s)
		await ride_out("street")
	# taxi rank
	s._hail_t = 1e6
	s._offer_t = 1e6
	var st: Dictionary = s.city.meta.stands[0]
	await go(Locator.way_of(st), Locator.s_of(s.city.graph, st))
	ok(await until(func() -> bool: return s.queue >= 0, 5.0), "rank: queueing at " + st.n)
	ok(await until(func() -> bool: return s.phase == P.BOARD, 90.0), "rank: passenger came")
	await ride_out("rank")
	# refuelling, rest
	s._hail_t = 1e6
	s._offer_t = 1e6
	for k: String in ["fuel", "conveni"]:
		var at := {}
		for d: Dictionary in s.city.meta.dest:
			if d.k == k:
				at = d
				break
		await go(Locator.way_of(at), Locator.s_of(s.city.graph, at))
		s.car.fuel = 8.0
		s.since_rest = 3.0
		ok(await until(func() -> bool: return s.near_poi.get("k", "") == k, 4.0), k + ": found at " + at.n)
		var h: float = Game.p.hour
		s.interact()
		await until(func() -> bool: return s.busy == "", 40.0)
		if k == "fuel":
			ok(s.car.fuel > 30.0, "fuel: tank %.0f L" % s.car.fuel)
		else:
			ok(s.since_rest < 0.2 and Game.p.hour > h + 0.4, "rest: %.1f h passed" % (Game.p.hour - h))
	# rules
	var kinds := []
	s.rules.violated.connect(func(k: String, _c: bool) -> void: kinds.append(k))
	s.car.brake = 0.0
	var t := s._t
	while s._t - t < 7.0:
		await get_tree().physics_frame
		s.car.linear_velocity = s.car.forward() * (s.loc.limit + 45.0) / 3.6
	ok("speed" in kinds or kinds.size() > 0, "rules: %s" % [kinds])
	# back to the depot
	var gate: Dictionary = s.city.meta.garage if s.city.meta.garage is Dictionary else s.city.meta.garage[0]
	await go(Locator.way_of(gate), Locator.s_of(s.city.graph, gate))
	ok(await until(func() -> bool: return s.near_poi.get("k", "") == "garage", 4.0), "depot reached")
	var rep := [{}]
	s.finished.connect(func(r: Dictionary) -> void: rep[0] = r)
	s.interact()
	await until(func() -> bool: return not rep[0].is_empty(), 5.0)
	ok(rep[0].get("trips", 0) == 3, "report: %s" % [rep[0]])
	print(region, ": ", "all ok" if bad == 0 else "%d failed" % bad)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.file))
	return bad
