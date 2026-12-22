class_name TitleScreen
extends Screen
signal go(what: String, arg: String)

var _menu: VBoxContainer
var _new: PanelContainer
var _region := "tokyo"
var _name: LineEdit


func _ready() -> void:
	backdrop("res://assets/ui/title.jpg", 0.18)
	var shade := TextureRect.new()
	var gt := GradientTexture2D.new()
	var gr := Gradient.new()
	gr.set_color(0, Color(0.01, 0.015, 0.03, 0.92))
	gr.set_color(1, Color(0.01, 0.015, 0.03, 0.0))
	gt.gradient = gr
	shade.texture = gt
	shade.set_anchors_preset(PRESET_LEFT_WIDE)
	shade.offset_right = 1050
	shade.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	add_child(shade)
	var v := column(110, 170, 620)
	var jp: Font = load("res://assets/fonts/NotoSansJP_700Bold.ttf")
	var t := Style.label("東京タクシー", 84, Color.WHITE)
	t.add_theme_font_override("font", jp)
	v.add_child(t)
	var t2 := Style.label("ドライバー", 84, Style.GOLD)
	t2.add_theme_font_override("font", jp)
	v.add_child(t2)
	v.add_child(Style.label(Settings.t("日本出租车模拟　东京 · 千叶", "東京・千葉　実在の道路を走る"), 24, Style.DIM))
	_menu = column(110, 560, 380)
	_fill_menu()
	var foot := Style.label("Map data © OpenStreetMap contributors, Overture Maps Foundation · Copernicus DEM", 14, Color(1, 1, 1, 0.45))
	Hud._place(foot, PRESET_BOTTOM_LEFT, Vector2(110, -46), Vector2(900, 20))
	add_child(foot)


func _fill_menu() -> void:
	for c in _menu.get_children():
		c.queue_free()
	if Game.exists():
		_menu.add_child(Style.button(Settings.t("继续营业", "つづきから"), func() -> void: go.emit("continue", ""), 26))
	_menu.add_child(Style.button(Settings.t("新的生涯", "はじめから"), _show_new, 26))
	_menu.add_child(Style.button(Settings.t("设置", "設定"), func() -> void: go.emit("settings", ""), 26))
	_menu.add_child(Style.button("中文 / 日本語", func() -> void:
		Settings.lang = "ja" if Settings.lang == "zh" else "zh"
		Settings.save()
		go.emit("title", ""), 20))
	_menu.add_child(Style.button(Settings.t("退出", "終了"), func() -> void: get_tree().quit(), 26))
	for b: Button in _menu.get_children().filter(func(x: Node) -> bool: return x is Button and not x.is_queued_for_deletion()):
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	focus_first.call_deferred(_menu)


func _show_new() -> void:
	if _new:
		_new.queue_free()
	_new = PanelContainer.new()
	_new.add_theme_stylebox_override("panel", Style.box(Style.PANEL, 16, Style.LINE, 34))
	Hud._place(_new, PRESET_CENTER_RIGHT, Vector2(-900, -330), Vector2(790, 0))
	var v := VBoxContainer.new()
	v.add_child(Style.label(Settings.t("入职申请", "入社手続き"), 32, Style.TEXT, true))
	v.add_child(Style.label(Settings.t("司机姓名", "乗務員氏名"), 18, Style.DIM))
	_name = LineEdit.new()
	_name.text = Settings.t("新人司机", "山田 太郎")
	_name.max_length = 12
	v.add_child(_name)
	v.add_child(Style.label(Settings.t("所属营业所", "所属営業所"), 18, Style.DIM))
	var grp := ButtonGroup.new()
	var h := HBoxContainer.new()
	for r in MapPack.available():
		var tar: Dictionary = Meter.tariffs()[r]
		var b := Button.new()
		b.toggle_mode = true
		b.button_group = grp
		b.button_pressed = r == _region
		b.custom_minimum_size = Vector2(350, 150)
		b.text = "%s\n%s\n%s ¥%d / %.2f km" % [region_name(r), tar.zone, Settings.t("起步价", "初乗"), tar.base_yen, tar.base_m / 1000.0]
		b.pressed.connect(func() -> void: _region = r)
		h.add_child(b)
	v.add_child(h)
	v.add_child(Style.label(Settings.t("从公司司机做起：公司提供车辆和燃料，营业额 55% 作为提成。\n积累口碑后可以申请个人出租车、买车、雇佣司机。", "まずは会社の乗務員から。車両と燃料は会社負担、歩合は営収の55%。\n実績を積めば個人タクシーの独立開業、増車、乗務員の採用もできます。"), 18, Style.DIM))
	var a := CheckButton.new()
	a.text = Settings.t("辅助：计价器自动开关", "アシスト: メーター自動操作")
	a.button_pressed = Settings.auto_meter
	a.toggled.connect(func(on: bool) -> void: Settings.auto_meter = on)
	v.add_child(a)
	v.add_child(spacer(6))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_child(Style.button(Settings.t("返回", "戻る"), func() -> void:
		_new.queue_free()
		_new = null
		focus_first(_menu)))
	row.add_child(Style.button(Settings.t("开始工作", "乗務を始める"), func() -> void:
		var n := _name.text.strip_edges()
		if Game.exists():
			Screen.ask(self, Settings.t("已有的生涯存档会被覆盖，确定吗？", "今のセーブデータは上書きされます。よろしいですか？"), func() -> void: _begin(n))
		else:
			_begin(n)))
	v.add_child(row)
	_new.add_child(v)
	add_child(_new)
	focus_first(h)


func _begin(n: String) -> void:
	Settings.save()
	Game.start_new(n if n else "山田 太郎", _region)
	go.emit("office", "")


static func region_name(r: String) -> String:
	return {"tokyo": Settings.t("东京都心", "東京都心"), "chiba": Settings.t("千叶・幕张", "千葉・幕張")}.get(r, r)
