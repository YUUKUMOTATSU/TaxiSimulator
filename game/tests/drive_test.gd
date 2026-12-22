extends Node
## Headless physics check on a flat plane: acceleration, braking, cornering, rest.

func run(args: PackedStringArray) -> int:
	var fail := 0
	for id: String in (args if args else PackedStringArray(Catalog.CARS.keys())):
		var w := Node3D.new()
		add_child(w)
		var g := StaticBody3D.new()
		var cs := CollisionShape3D.new()
		cs.shape = WorldBoundaryShape3D.new()
		g.add_child(cs)
		w.add_child(g)
		var c := PlayerCar.new()
		w.add_child(c)
		c.setup(id, "black")
		c.place(Vector3.ZERO, Vector3.FORWARD)
		c.gear = PlayerCar.Gear.P
		await _wait(120)
		var rest := c.position
		await _wait(120)
		var drift := c.position.distance_to(rest)
		var y := c.position.y
		c.gear = PlayerCar.Gear.D
		await _wait(360)
		var creep := c.speed * 3.6
		c.throttle = 1.0
		var t100 := 0.0
		while c.speed * 3.6 < 100.0 and t100 < 30.0:
			await get_tree().physics_frame
			t100 += 1.0 / 120.0
		c.throttle = 0.0
		c.brake = 1.0
		var p0 := c.position
		var v0 := c.speed
		var n := 0
		while c.speed > 0.05 and n < 1200:
			n += 1
			await get_tree().physics_frame
		var stop := p0.distance_to(c.position)
		c.brake = 0.0
		# steady 40 km/h circle
		c.steer = 0.55
		for i in 900:
			c.throttle = clampf((40.0 / 3.6 - c.speed) * 0.3, 0.0, 1.0)
			await get_tree().physics_frame
		var lat := absf(c.accel.x)
		var roll := rad_to_deg(absf(c.rotation.z))
		c.steer = 1.0
		for i in 900:
			c.throttle = clampf((8.0 / 3.6 - c.speed) * 0.3, 0.0, 1.0)
			await get_tree().physics_frame
		var r := c.speed / maxf(absf(c.angular_velocity.y), 0.01)
		print("%-8s y %.3f drift %.4f creep %.1f km/h  0-100 %.1f s  stop from %.0f: %.1f m  lat %.2f g roll %.1f  turn r %.1f m  fuel %.3f" % [id, y, drift, creep, t100, v0 * 3.6, stop, lat, roll, r, c.fuel])
		if absf(y) > 0.03 or drift > 0.01 or creep < 3 or creep > 12 or t100 > 20 or stop > 60 or lat < 0.15 or r > 6.5:
			fail += 1
			print("  FAILED")
		w.free()
	print("drive_test: ", "ok" if fail == 0 else "%d failed" % fail)
	return fail


func _wait(n: int) -> void:
	for i in n:
		await get_tree().physics_frame
