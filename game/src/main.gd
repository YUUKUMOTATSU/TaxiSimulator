class_name Main
extends Node
## Moves between the title, the depot and the road.

var shift: Shift
var cabin: Cabin
var cam: CamRig
var driver: Driver
var hud: Hud
var page: Control
var _pause: PauseMenu
var _ui := CanvasLayer.new()
var _load: Control


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_child(_ui)
	_ui.layer = 5
	get_tree().auto_accept_quit = false
	Settings.changed.connect(_settings_changed)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("drive="):          # straight onto the road with a throwaway career
			Game.file = "user://demo.json"
			Game.p = Game.fresh("Demo", a.trim_prefix("drive="))
			drive(Game.p.region)
			return
	show_title()


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		if shift and shift.ready_to_drive:
			shift.end()
		get_tree().quit()


func _swap(p: Control) -> void:
	if page and is_instance_valid(page):
		page.queue_free()
	page = p
	if p:
		_ui.add_child(p)


func show_title() -> void:
	Controls.capture(false)
	var t := TitleScreen.new()
	t.go.connect(_goto)
	_swap(t)


func _goto(what: String, arg: String) -> void:
	match what:
		"title": show_title()
		"continue":
			if Game.load_game():
				_goto("office", "")
		"office":
			var o := OfficeScreen.new()
			o.go.connect(_goto)
			_swap(o)
		"settings": _settings()
		"drive": drive(arg)


func _settings() -> void:
	var s := SettingsScreen.new()
	s.closed.connect(func() -> void:
		if page is TitleScreen:
			show_title()
		elif page is OfficeScreen:
			(page as OfficeScreen).refresh()
		elif _pause:
			_pause.visible = true
			Screen.focus_first(_pause))
	_ui.add_child(s)


func _settings_changed() -> void:
	if shift and shift.city:
		shift.city.sky.apply_quality(Settings.quality)
		shift.city.view_tiles = Settings.view_tiles
		if driver:
			driver.car = shift.car


# ----------------------------------------------------------------- driving
func drive(region: String) -> void:
	_swap(null)
	_loading(region)
	await get_tree().process_frame
	await get_tree().process_frame
	shift = Shift.new()
	shift.process_mode = Node.PROCESS_MODE_PAUSABLE
	add_child(shift)
	shift.finished.connect(_finished)
	await shift.start(region)
	MapMesh.of(shift.city)
	cam = CamRig.new()
	shift.add_child(cam)
	cam.mode = CamRig.CHASE
	cam.attach(shift.car)
	shift.crash.connect(cam.shake)
	cabin = Cabin.new()
	shift.add_child(cabin)
	cabin.setup(shift)
	cam.mode_changed.connect(cabin.set_inside)
	driver = Driver.new()
	driver.shift = shift
	driver.car = shift.car
	shift.add_child(driver)
	driver.camera.connect(func() -> void: cam.set_mode(cam.mode + 1))
	driver.pause.connect(pause)
	driver.map.connect(open_map)
	hud = Hud.new()
	_ui.add_child(hud)
	hud.setup(shift)
	Audio.attach(shift.car)
	Controls.capture(true)
	if _load:
		_load.queue_free()
		_load = null
	print("on duty: ", region, ", ", shift.traffic.cars.size(), " cars")
	if int(Game.p.tutorial) == 0:
		Game.p.tutorial = 1
		_tips()


func _loading(region: String) -> void:
	_load = Screen.new()
	(_load as Screen).backdrop("res://assets/ui/loading.jpg", 0.55)
	var v := (_load as Screen).column(110, -230, 900, Control.PRESET_BOTTOM_LEFT)
	v.add_child(Style.label(TitleScreen.region_name(region), 46, Style.TEXT, true))
	var tips: Array = [["空车时，顶灯和“空車”屏都会亮起，路边乘客看到才会招手。", "空車のときは行灯と「空車」表示が点灯します。"],
		["时速 10 公里以下会按时间计费，堵车时计价器也会走。", "時速10km以下では時間でもメーターが上がります。"], ["22 点到次日 5 点，深夜加价 20%。", "22時から翌5時は深夜割増2割です。"],
		["下雨天和末班车之后，打车的人会明显变多。", "雨の日と終電後は需要が増えます。"], ["急刹、急加速和急转弯都会让乘客扣分。", "急ブレーキ・急加速・急ハンドルは評価を下げます。"]]
	var t: Array = tips[randi() % tips.size()]
	v.add_child(Style.label(Settings.t(t[0], t[1]), 22, Style.DIM))
	v.add_child(Style.label(Settings.t("正在载入街区…", "街を読み込んでいます…"), 18, Style.GOLD))
	_ui.add_child(_load)


func _tips() -> void:
	for q: Array in [[1.0, "欢迎入职！按 %s 把计价器切到「空車」就开始揽客。" % Controls.glyph("meter"), "ようこそ！%s でメーターを「空車」にすると営業開始です。" % Controls.glyph("meter")],
			[7.0, "三种接客方式：路边招手（黄色标记）、手机派单、车站前候客点排队（地图上的 T）。", "お客様は3通り。流し（黄色の印）、アプリ配車、駅前のりばの付け待ち（地図の T）。"],
			[14.0, "乘客上车后按 %s 启动计价器，到达后停稳再按一次结算。" % Controls.glyph("meter"), "乗車後に %s で賃走、到着して停車したらもう一度押して支払。" % Controls.glyph("meter")]]:
		get_tree().create_timer(q[0], false).timeout.connect(func() -> void:
			if hud and is_instance_valid(hud):
				hud.toast(Settings.t(q[1], q[2]), "good"))


func pause() -> void:
	if _pause or shift == null:
		return
	get_tree().paused = true
	Controls.capture(false)
	_pause = PauseMenu.new()
	_ui.add_child(_pause)
	_pause.go.connect(func(what: String) -> void:
		match what:
			"settings":
				_pause.visible = false
				_settings()
				return
			"end":
				Screen.ask(_pause, Settings.t("结束今天的乘务并结算吗？", "本日の乗務を終えて精算しますか？"), func() -> void:
					_resume()
					shift.end())
				return
		_resume()
		if what == "tow":
			shift.tow()
		elif what == "map":
			open_map())


func _resume() -> void:
	if _pause:
		_pause.queue_free()
		_pause = null
	get_tree().paused = false
	Controls.capture(true)


func open_map() -> void:
	if shift == null:
		return
	get_tree().paused = true
	Controls.capture(false)
	var m := MapView.new()
	_ui.add_child(m)
	m.setup(shift)
	m.closed.connect(func() -> void:
		get_tree().paused = false
		Controls.capture(true))


func _finished(r: Dictionary) -> void:
	get_tree().paused = false
	Controls.capture(false)
	Audio.attach(null)
	hud.queue_free()
	hud = null
	shift.queue_free()
	shift = null
	driver = null
	cam = null
	var s := ReportScreen.new()
	s.setup(r)
	_swap(s)
	s.closed.connect(func() -> void: _goto("office", ""))
