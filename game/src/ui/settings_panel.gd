class_name SettingsScreen
extends Screen
signal closed

var _tabs := TabContainer.new()
var _wait := ""                 # action being rebound
var _wait_b: Button


func _ready() -> void:
	backdrop("", 0.985)
	var t := Style.label(Settings.t("设置", "設定"), 36, Style.TEXT, true)
	Hud._place(t, PRESET_TOP_LEFT, Vector2(260, 50), Vector2(400, 50))
	add_child(t)
	_tabs.set_anchors_preset(PRESET_FULL_RECT)
	_tabs.offset_left = 260
	_tabs.offset_right = -260
	_tabs.offset_top = 120
	_tabs.offset_bottom = -110
	add_child(_tabs)
	var ok := Style.button(Settings.t("完成", "完了"), _close, 24)
	Hud._place(ok, PRESET_BOTTOM_RIGHT, Vector2(-460, -90), Vector2(200, 54))
	add_child(ok)
	_build()


func _close() -> void:
	Settings.save()
	closed.emit()
	queue_free()


func _build() -> void:
	var v := _page(Settings.t("画面", "画質"))
	_choice(v, Settings.t("画质", "画質"), "quality", [Settings.t("低", "低"), Settings.t("中", "中"), Settings.t("高", "高"), Settings.t("极致", "最高")], [0, 1, 2, 3])
	_choice(v, Settings.t("渲染分辨率", "描画解像度"), "scale", ["50% (FSR2)", "67% (FSR2)", "77% (FSR2)", "100%"], [0.5, 0.67, 0.77, 1.0])
	_choice(v, Settings.t("视野距离", "描画距離"), "view_tiles", [Settings.t("近 0.8 km", "近 0.8 km"), "1.0 km", "1.3 km", Settings.t("远 1.8 km", "遠 1.8 km")], [3, 4, 5, 7])
	_toggle(v, Settings.t("全屏", "フルスクリーン"), "fullscreen")
	_toggle(v, Settings.t("垂直同步", "垂直同期"), "vsync")
	_toggle(v, Settings.t("后视镜实时反射", "ミラーのリアルタイム反射"), "mirrors")
	_slide(v, Settings.t("驾驶舱视野角", "運転席視野角"), "fov", 55, 95, 1)
	_slide(v, Settings.t("车流密度", "交通量"), "traffic", 0.2, 1.6, 0.1)
	v = _page(Settings.t("操作", "操作"))
	_slide(v, Settings.t("鼠标灵敏度", "マウス感度"), "mouse_sens", 0.3, 3.0, 0.1)
	_toggle(v, Settings.t("鼠标转向（按住右键看四周）", "マウス操舵（右ボタンで視点移動）"), "mouse_steer")
	_slide(v, Settings.t("手柄视角灵敏度", "スティック視点感度"), "stick_sens", 0.3, 2.5, 0.1)
	_slide(v, Settings.t("手柄转向死区", "ステアリング遊び"), "deadzone", 0.0, 0.3, 0.01)
	_slide(v, Settings.t("手柄转向曲线", "ステアリングカーブ"), "steer_linearity", 1.0, 3.0, 0.1)
	_slide(v, Settings.t("手柄震动", "コントローラー振動"), "vibration", 0.0, 1.0, 0.1)
	_toggle(v, Settings.t("视角上下反转", "視点の上下反転"), "invert_y")
	v = _page(Settings.t("按键", "キー設定"))
	_keys(v)
	v = _page(Settings.t("辅助与真实度", "アシスト・リアル度"))
	_toggle(v, Settings.t("自动开关车门", "ドア自動開閉"), "auto_door")
	_toggle(v, Settings.t("自动操作计价器", "メーター自動操作"), "auto_meter")
	_toggle(v, Settings.t("转向灯自动回位", "ウインカー自動戻り"), "auto_blinker")
	_toggle(v, Settings.t("交通违章罚款", "交通違反の反則金"), "fines")
	_choice(v, Settings.t("时间流速", "時間の流れ"), "time_scale", [Settings.t("真实 ×1", "等倍 ×1"), "×3", "×6", "×10"], [1.0, 3.0, 6.0, 10.0])
	_choice(v, Settings.t("语言", "言語"), "lang", ["中文", "日本語"], ["zh", "ja"])
	v = _page(Settings.t("声音", "サウンド"))
	for q: Array in [["master", Settings.t("总音量", "全体")], ["engine", Settings.t("发动机", "エンジン")], ["world", Settings.t("环境", "環境音")], ["ui", Settings.t("提示音", "効果音")]]:
		var h := _row(v, q[1])
		var s := HSlider.new()
		s.min_value = 0.0
		s.max_value = 1.0
		s.step = 0.05
		s.value = Settings.vol[q[0]]
		s.custom_minimum_size = Vector2(420, 30)
		s.value_changed.connect(func(x: float) -> void:
			Settings.vol[q[0]] = x
			AudioServer.set_bus_volume_db(0, linear_to_db(maxf(Settings.vol.master, 0.0001))))
		h.add_child(s)
	focus_first.call_deferred(_tabs)


func _page(n: String) -> VBoxContainer:
	var s := ScrollContainer.new()
	s.name = n
	s.follow_focus = true
	s.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	var v := VBoxContainer.new()
	v.size_flags_horizontal = SIZE_EXPAND_FILL
	s.add_child(v)
	_tabs.add_child(s)
	return v


func _row(v: Container, text: String) -> HBoxContainer:
	var h := HBoxContainer.new()
	h.custom_minimum_size.y = 46
	var l := Style.label(text, 21)
	l.size_flags_horizontal = SIZE_EXPAND_FILL
	h.add_child(l)
	v.add_child(h)
	return h


func _toggle(v: Container, text: String, k: String) -> void:
	var b := CheckButton.new()
	b.button_pressed = Settings.get(k)
	b.toggled.connect(func(on: bool) -> void: Settings.set(k, on))
	_row(v, text).add_child(b)


func _choice(v: Container, text: String, k: String, names: Array, vals: Array) -> void:
	var b := OptionButton.new()
	b.custom_minimum_size.x = 260
	for i in names.size():
		b.add_item(names[i])
		if (vals[i] is String and vals[i] == Settings.get(k)) or (not vals[i] is String and is_equal_approx(vals[i], Settings.get(k))):
			b.select(i)
	b.item_selected.connect(func(i: int) -> void: Settings.set(k, vals[i]))
	_row(v, text).add_child(b)


func _slide(v: Container, text: String, k: String, a: float, b: float, st: float) -> void:
	var h := _row(v, text)
	var n := Style.label("", 19, Style.GOLD)
	n.custom_minimum_size.x = 70
	var s := HSlider.new()
	s.min_value = a
	s.max_value = b
	s.step = st
	s.value = Settings.get(k)
	s.custom_minimum_size = Vector2(420, 30)
	n.text = str(snappedf(s.value, 0.01))
	s.value_changed.connect(func(x: float) -> void:
		Settings.set(k, x)
		n.text = str(snappedf(x, 0.01)))
	h.add_child(s)
	h.add_child(n)


func _keys(v: VBoxContainer) -> void:
	_row(v, Settings.t("动作", "操作")).add_child(Style.label(Settings.t("键盘　　　　　　　DualSense", "キーボード　　　　DualSense"), 18, Style.DIM))
	for a: String in Controls.MAP:
		if Controls.MAP[a][3] == "":
			continue
		var h := _row(v, Controls.label(a))
		for pad in [false, true]:
			var was := Controls.pad
			Controls.pad = pad
			var g := Controls.glyph(a)
			Controls.pad = was
			var b := Button.new()
			b.text = g
			b.custom_minimum_size.x = 170
			b.disabled = pad and Controls.MAP[a][1].is_empty()
			b.pressed.connect(func() -> void:
				_wait = a
				_wait_b = b
				b.text = Settings.t("请按键…", "キーを押す…"))
			h.add_child(b)
	v.add_child(Style.button(Settings.t("恢复默认", "初期設定に戻す"), func() -> void:
		Controls.reset_binds()
		_rebuild()))


func _rebuild() -> void:
	var c := _tabs.current_tab
	for x in _tabs.get_children():
		_tabs.remove_child(x)
		x.queue_free()
	_build()
	_tabs.current_tab = c


func _input(e: InputEvent) -> void:
	if _wait == "":
		if e.is_action_pressed("ui_cancel"):
			get_viewport().set_input_as_handled()
			_close()
		return
	if e is InputEventKey and e.pressed:
		if e.physical_keycode != KEY_ESCAPE:
			Controls.rebind(_wait, e.physical_keycode)
	elif e is InputEventJoypadButton and e.pressed:
		Controls.rebind(_wait, 0, e.button_index)
	else:
		return
	_wait = ""
	get_viewport().set_input_as_handled()
	_rebuild()
