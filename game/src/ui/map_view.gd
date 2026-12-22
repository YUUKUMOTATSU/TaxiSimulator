class_name MapView
extends Screen
## Full-screen city map.
signal closed
var shift: Shift
var _m: NavMap


func setup(s: Shift) -> void:
	shift = s
	_m = NavMap.new()
	_m.set_anchors_preset(PRESET_FULL_RECT)
	_m.follow = false
	_m.heading_up = false
	_m.labels = true
	add_child(_m)
	_m.setup(s)
	_m.zoom = 0.30
	_m.process_mode = Node.PROCESS_MODE_ALWAYS
	_m.centre = Vector2(s.car.global_position.x, s.car.global_position.z)
	var p := PanelContainer.new()
	Hud._place(p, PRESET_TOP_LEFT, Vector2(40, 36), Vector2(0, 0))
	p.add_child(Style.label("%s　%s\n%s" % [TitleScreen.region_name(s.city.region), Meter.tariffs()[s.city.region].zone,
		Settings.t("拖动／右摇杆：移动　滚轮／L2 R2：缩放　[%s] 关闭\nT 出租车候客点　油 加油站　便 便利店（休息）　営 营业所", "ドラッグ／右スティック: 移動　ホイール／L2 R2: 拡大縮小　[%s] 閉じる\nT のりば　油 給油所　便 コンビニ（休憩）　営 営業所") % Controls.glyph("map")], 18))
	add_child(p)


func _process(dt: float) -> void:
	var l := Input.get_vector("look_left", "look_right", "look_up", "look_down", 0.2)
	_m.centre += l * dt * 900.0 / _m.zoom * 0.8
	var z := Input.get_action_strength("throttle") - Input.get_action_strength("brake")
	if absf(z) > 0.1:
		_m.zoom = clampf(_m.zoom * exp(z * dt * 1.5), 0.05, 2.0)


func _input(e: InputEvent) -> void:
	if e.is_action_pressed("map") or e.is_action_pressed("pause") or e.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		closed.emit()
		queue_free()
	elif e is InputEventMouseMotion and e.button_mask & MOUSE_BUTTON_MASK_LEFT:
		_m.centre -= e.relative / _m.zoom
	elif e is InputEventMouseButton and e.pressed and e.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		var was := _m.to_world(e.position)
		_m.zoom = clampf(_m.zoom * (1.18 if e.button_index == MOUSE_BUTTON_WHEEL_UP else 1.0 / 1.18), 0.05, 2.0)
		_m.centre = was - (e.position - _m.size * 0.5) / _m.zoom
