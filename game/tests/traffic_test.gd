extends Node
## Runs traffic for a while without a player and reports flow, overlaps and jams.

func run(args: PackedStringArray) -> int:
	var region := args[0] if args.size() else "tokyo"
	var c := City.new()
	c.set_process(false)
	add_child(c)
	c.load_region(region)
	var pl := PlayerCar.new()
	add_child(pl)
	pl.setup("jpntaxi", "black")
	pl.freeze = true
	var stand: Dictionary = c.meta.stands[int(args[1]) if args.size() > 1 else 0]
	var w := int(stand.e) * 2 + (0 if int(stand.f) else 1)
	var q := c.graph.way_point(w, 5.0) + Vector3(0, 60, 0)      # out of everybody's way
	pl.position = q
	var t := Traffic.new()
	add_child(t)
	t.setup(c, pl)
	pl.position.y -= 50.0
	var pp := People.new()
	add_child(pp)
	pp.setup(c, t, pl)
	var states := [0, 0, 0, 0]
	var overlaps := 0
	var moved := 0.0
	var samples := 0
	var stuck := 0
	var t0 := Time.get_ticks_msec()
	for i in 120 * 40:
		Signals.time += 1.0 / 120.0
		await get_tree().physics_frame
		if i % 120 == 0 and i > 600:
			for u in pp.walkers:
				states[u.state] += 1
			for a in t.cars:
				samples += 1
				moved += a.v
				if a.wait > 45.0:
					stuck += 1
				for b in t.near(a.global_position, 8.0):
					if b != a and a.get_instance_id() < b.get_instance_id():
						var r := (b.global_position - a.global_position)
						var al := absf(r.dot(a.fwd))
						var la := absf(r.dot(RoadGraph.left_of(a.fwd)))
						if absf(r.y) < 1.5 and absf(a.fwd.dot(b.fwd)) > 0.9 and al < (a.half + b.half) * 0.9 and la < (a.width + b.width) * 0.42:
							overlaps += 1
	print("cars %d  mean speed %.1f km/h  overlaps/sample %.4f  stuck %.3f  cpu %.2f ms per 60 Hz step" % [
		t.cars.size(), moved / maxf(samples, 1) * 3.6, float(overlaps) / maxf(samples, 1), float(stuck) / maxf(samples, 1), (Time.get_ticks_msec() - t0) / 2400.0])
	print("people %d  walk %d goto %d wait %d cross %d  place %.2f" % [pp.walkers.size(), states[0], states[1], states[2], states[3], pp.place])
	return 0 if t.cars.size() > 30 and moved / maxf(samples, 1) > 1.5 else 1
