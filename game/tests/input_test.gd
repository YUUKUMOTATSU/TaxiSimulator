extends Node
## Plays through the menus and drives with synthetic keyboard, mouse and DualSense events.
var bad := 0
var m: Main


func ok(c: bool, what: String) -> void:
	print("  ", "ok    " if c else "FAIL  ", what)
	if not c:
		bad += 1


func key(k: Key, down := true) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = k
	e.keycode = k
	e.pressed = down
	Input.parse_input_event(e)


func tap(k: Key) -> void:
	key(k)
	await wait(0.05)
	key(k, false)
	await wait(0.05)


func axis(a: JoyAxis, v: float) -> void:
	var e := InputEventJoypadMotion.new()
	e.axis = a
	e.axis_value = v
	Input.parse_input_event(e)


func button(b: JoyButton) -> void:
	for d in [true, false]:
		var e := InputEventJoypadButton.new()
		e.button_index = b
		e.pressed = d
		e.pressure = 1.0 if d else 0.0
		Input.parse_input_event(e)
		await wait(0.05)


func wait(s: float) -> void:
	for i in int(s * 120.0):
		await get_tree().physics_frame


func find(root: Node, text: String) -> Button:
	for b in root.find_children("*", "Button", true, false):
		if text in b.text and not b.is_queued_for_deletion():
			return b
	return null


func run(_a: PackedStringArray) -> int:
	Game.file = "user://input_test.json"
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.file))
	Settings.lang = "zh"
	Settings.mouse_steer = false
	m = Main.new()
	add_child(m)
	await wait(0.2)
	ok(m.page is TitleScreen, "title")
	find(m.page, "新的生涯").pressed.emit()
	await wait(0.1)
	(m.page as TitleScreen)._region = "chiba"
	find(m.page, "开始工作").pressed.emit()
	await wait(0.2)
	var day: int = Game.p.day
	ok(m.page is OfficeScreen and Game.p.region == "chiba", "new career opens the depot")
	find(m.page, "早班").pressed.emit()
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < 40000:
		await get_tree().physics_frame
		if m.shift and m.shift.ready_to_drive and m.hud:
			break
	ok(m.shift != null and m.shift.ready_to_drive, "on the road")
	await wait(0.5)
	var s := m.shift
	var c := s.car
	var st := s.meter.state
	await tap(KEY_T)
	ok(st == Meter.State.OFF and s.meter.state == Meter.State.VACANT, "T: meter to vacant")
	key(KEY_W)
	await wait(2.5)
	ok(c.speed > 4.0, "W: %.0f km/h" % (c.speed * 3.6))
	key(KEY_A)
	await wait(0.25)
	ok(c.steer < -0.05, "A: steers left %.2f" % c.steer)
	key(KEY_A, false)
	key(KEY_W, false)
	key(KEY_S)
	await wait(3.0)
	ok(absf(c.speed) < 0.3, "S: stops")
	key(KEY_S, false)
	await tap(KEY_R)
	ok(c.gear == PlayerCar.Gear.R, "R: reverse")
	key(KEY_W)
	await wait(1.5)
	ok(c.speed < -0.8, "reversing %.1f km/h" % (c.speed * 3.6))
	key(KEY_W, false)
	key(KEY_S)
	await wait(1.5)
	key(KEY_S, false)
	await tap(KEY_R)
	var mode := m.cam.mode
	await tap(KEY_C)
	ok(m.cam.mode != mode, "C: camera")
	await tap(KEY_Q)
	ok(c.blinker == -1, "Q: left indicator")
	await tap(KEY_F)
	ok(c.head == 1, "F: lights")
	await tap(KEY_ESCAPE)
	ok(get_tree().paused and m._pause != null, "Esc: paused")
	await tap(KEY_ESCAPE)
	ok(not get_tree().paused and m._pause == null, "Esc: resumed")
	await tap(KEY_M)
	ok(get_tree().paused, "M: map")
	await tap(KEY_M)
	ok(not get_tree().paused, "M: map closed")
	# DualSense
	axis(JOY_AXIS_TRIGGER_RIGHT, 0.7)
	await wait(2.0)
	ok(c.throttle > 0.4 and c.speed > 2.0 and Controls.pad, "R2: throttle %.2f, %.0f km/h" % [c.throttle, c.speed * 3.6])
	axis(JOY_AXIS_LEFT_X, 0.8)
	await wait(0.4)
	ok(c.steer > 0.1, "L stick: %.2f" % c.steer)
	axis(JOY_AXIS_LEFT_X, 0.0)
	axis(JOY_AXIS_TRIGGER_RIGHT, 0.0)
	axis(JOY_AXIS_TRIGGER_LEFT, 0.8)
	await wait(2.5)
	ok(absf(c.speed) < 0.3, "L2: stops")
	mode = m.cam.mode
	await button(JOY_BUTTON_DPAD_UP)
	ok(m.cam.mode != mode, "D-pad up: camera")
	st = s.meter.state
	await button(JOY_BUTTON_BACK)
	ok(s.meter.state != st, "Create: off duty")
	await button(JOY_BUTTON_START)
	ok(get_tree().paused, "Options: paused")
	find(m._pause, "直接收车").pressed.emit()
	await wait(0.1)
	find(m._pause, "确定").pressed.emit()
	await wait(0.5)
	ok(m.page is ReportScreen and m.shift == null, "report")
	find(m.page, "营业所").pressed.emit()
	await wait(0.2)
	ok(m.page is OfficeScreen and Game.p.day == day + 2, "back at the depot, day %d" % Game.p.day)
	ok(Game.exists() and Game.load_game() and Game.p.stats.shifts == 1, "career saved")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.file))
	print("input: ", "all ok" if bad == 0 else "%d failed" % bad)
	return bad
