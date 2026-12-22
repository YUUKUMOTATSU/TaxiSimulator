extends Node
## Plays part of a duty: -- duty_test region seconds hour rides
var log_ := []
var bad := 0

func run(a: PackedStringArray) -> int:
	var region := a[0] if a.size() else "tokyo"
	var secs := float(a[1]) if a.size() > 1 else 240.0
	Game.file = "user://duty_test.json"
	Game.p = Game.fresh("Bot", region)
	Game.p.hour = float(a[2]) if a.size() > 2 else 9.0
	Settings.auto_door = true
	Settings.auto_meter = false
	seed(int(a[3]) if a.size() > 3 else 1)
	Ride.scale = 0.35
	var s := Shift.new()
	add_child(s)
	var viol := {}
	var money := []
	var fares := []
	var phases := {}
	await s.start(region)
	s.notice.connect(func(t: String, _k: String) -> void: print("  %5.0fs  %s" % [s._t, t]))
	s.rules.violated.connect(func(k: String, _c: bool) -> void:
		viol[k] = viol.get(k, 0) + 1
		print("  %5.0fs  VIOLATION %s at %s kmh %.0f" % [s._t, k, s.loc.road(), s.car.speed * 3.6]))
	s.receipt.connect(func(r: Ride) -> void:
		fares.append(r.fare)
		print("  %5.0fs  RECEIPT %s -> %s  %s  %.2f km (planned %.2f, est ¥%d)  ¥%d  ★%.1f %s discomfort %.2f" % [s._t, r.source, r.dest_name, r.type, r.driven / 1000.0, r.planned / 1000.0, r.estimate, r.fare, r.stars, r.notes, r.discomfort]))
	s.offered.connect(func(r: Ride) -> void: print("  %5.0fs  offer %s %.0f m" % [s._t, r.from_name, r.pickup_m]))
	var hails := [0]
	var b := Bot.new()
	add_child(b)
	b.setup(s)
	var last := -1
	var t0 := Time.get_ticks_msec()
	var worst := 0.0
	var off := 0
	var fell := 0
	var hist := {"red": 0, "queue": 0, "serve": 0, "slow": 0, "go": 0}
	while s._t < secs and Time.get_ticks_msec() - t0 < 45000:
		await get_tree().physics_frame
		if s.phase != last:
			last = s.phase
			print("  %5.0fs  phase %s  %s" % [s._t, Shift.Phase.keys()[last], s.loc.road()])
		worst = maxf(worst, b.stuck)
		var kmh := s.car.speed * 3.6
		hist["go" if kmh > 25.0 else ("slow" if kmh > 2.0 else ("serve" if s.phase in [2, 3, 6, 7, 8] else ("queue" if b.ghost.target_gap < 6.0 else "red")))] += 1
		if int(s._t * 120.0) % 2400 == 0:
			var lead := ""
			for x in s.traffic.near(s.car.global_position, 16.0):
				var r := x.global_position - s.car.global_position
				if absf(r.dot(RoadGraph.left_of(s.car.forward()))) < 2.0 and r.dot(s.car.forward()) > 0.0:
					lead += " lead %s %.0fm wait %.0f stop %.0f gap %.0f turn %d;" % [x.model.model, r.dot(s.car.forward()), x.wait, x.stop_at, x.target_gap, x.turn]
			print("  %5.0fs  v %.0f  left %.0f  planned %.0f  stop %.0f gap %.0f turn %d  %s%s" % [s._t, s.car.speed * 3.6, s.nav.left, s.nav.length, b.ghost.stop_at, b.ghost.target_gap, b.ghost.turn, s.loc.road(), lead])
		if a.has("trace") and int(s._t * 120.0) % 480 == 0:
			var h := b.ghost
			print("  %5.0fs  v %.1f thr %.2f brk %.2f stop %.1f gap %.1f lim %.1f s %.0f/%.0f lost %.1f left %.0f acc %.2f way %d ctl %d" % [s._t, s.car.speed * 3.6, s.car.throttle, s.car.brake, h.stop_at, h.target_gap,
				b.path.limit(h.s) * 3.6, h.s, b.path.total(), b.lost, s.nav.left, h.acc, s.loc.way, s.city.graph.control(s.loc.way)])
			var mk := ""
			for m in b.path.marks.slice(0, 2):
				var j := s.city.graph.exit_junction(m.way)
				mk += " [way %d s %.0f enter %.0f leave %.0f turn %d st %d]" % [m.way, m.s, m.enter, m.leave, m.turn, Signals.state(j, s.city.graph.group(m.way)) if j >= 0 else -1]
			var nb := ""
			for x in s.traffic.near(s.car.global_position, 45.0):
				var r := x.global_position - s.car.global_position
				if r.length() < 45.0 and absf(r.dot(RoadGraph.left_of(s.car.forward()))) < 2.5 and r.dot(s.car.forward()) > 0.0:
					nb += " (%s a %.1f l %.1f v %.1f w %.0f gap %.1f stop %.1f turn %d st %d)" % [x.model.model, r.dot(s.car.forward()), r.dot(RoadGraph.left_of(s.car.forward())), x.v, x.wait, x.target_gap, x.stop_at, x.turn, x.path.marks[0].turn if x.path.marks.size() else -9]
			print("     >> ", mk, nb)
		if b.stuck > 8.0 and int(s._t * 120.0) % 1200 == 0 and b.ghost.stop_at > 50.0 and b.ghost.target_gap > 50.0:
			var hit := []
			for q in s.car.get_colliding_bodies():
				hit.append("%s/%d" % [q.get_class(), q.collision_layer if q is CollisionObject3D else -1])
			print("  %5.0fs  STUCK thr %.2f brk %.2f gear %d hand %s steer %.2f lost %.1f fuel %.1f touching %s point %s fwd %s path %s at %s v %s" % [s._t, s.car.throttle, s.car.brake, s.car.gear, s.car.handbrake, s.car.steer, b.lost, s.car.fuel, hit, s.car.to_local(s.car.touch), s.car.forward(), b.path.at(b.ghost.s), s.car.global_position, s.car.linear_velocity])
		if b.lost > 5.0:
			off += 1
		if s.car.global_position.y < s.city.ground(s.car.global_position) - 3.0:
			fell += 1
	print("traffic target %d of room %.1f lane km" % [s.traffic.target, s.traffic.room])
	print("%s: %.0f sim s in %.0f s  km %.2f  rides %d  fares %s  violations %s  time %s  longest stop %.0f s  off path %d  below ground %d  damage %.3f" % [
		region, s._t, (Time.get_ticks_msec() - t0) / 1000.0, Game.today.km, fares.size(), fares, viol, hist, worst, off, fell, s.car.damage])
	return 0
