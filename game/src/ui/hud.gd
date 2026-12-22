class_name Hud
extends Control
## Everything drawn over the road while driving.

var shift: Shift
var map: NavMap
var _top := Control.new()
var _dash := Control.new()
var _marks := Control.new()
var _toasts := VBoxContainer.new()
var _sub := PanelContainer.new()
var _sub_who: Label
var _sub_text: Label
var _sub_t := 0.0
var _offer := PanelContainer.new()
var _offer_box: VBoxContainer
var _receipt := PanelContainer.new()
var _receipt_t := 0.0
var _hint := PanelContainer.new()
var _hint_l: Label
var _ride_l: RichTextLabel
var _ride_p := PanelContainer.new()
var _tired := ColorRect.new()
var _flash := 0.0
var _gain := 0.0
var _gain_text := ""
var _gain_c := Color.WHITE
var tips := true


func setup(s: Shift) -> void:
	shift = s
	theme = Style.theme()
	set_anchors_preset(PRESET_FULL_RECT)
	mouse_filter = MOUSE_FILTER_IGNORE
	_tired.set_anchors_preset(PRESET_FULL_RECT)
	_tired.mouse_filter = MOUSE_FILTER_IGNORE
	_tired.color = Color(0, 0, 0, 0)
	add_child(_tired)
	for c: Control in [_marks, _top, _dash]:
		c.set_anchors_preset(PRESET_FULL_RECT)
		c.mouse_filter = MOUSE_FILTER_IGNORE
		add_child(c)
	_marks.draw.connect(_draw_marks)
	_top.draw.connect(_draw_top)
	_dash.draw.connect(_draw_dash)
	# map
	var frame := Panel.new()
	frame.add_theme_stylebox_override("panel", Style.box(Color(0.02, 0.025, 0.035, 0.95), 14, Color(1, 1, 1, 0.16), 0, 2))
	_place(frame, PRESET_BOTTOM_RIGHT, Vector2(-464, -372), Vector2(440, 348))
	add_child(frame)
	map = NavMap.new()
	map.set_anchors_preset(PRESET_FULL_RECT)
	map.offset_left = 3
	map.offset_top = 3
	map.offset_right = -3
	map.offset_bottom = -3
	frame.add_child(map)
	map.setup(s)
	var strip := Control.new()
	strip.set_anchors_preset(PRESET_FULL_RECT)
	strip.mouse_filter = MOUSE_FILTER_IGNORE
	strip.draw.connect(_draw_nav.bind(strip))
	frame.add_child(strip)
	map.set_meta("strip", strip)
	# passenger card
	_ride_p.add_theme_stylebox_override("panel", Style.box(Style.BG, 12, Style.LINE, 14))
	_place(_ride_p, PRESET_BOTTOM_LEFT, Vector2(24, -330), Vector2(410, 0))
	_ride_p.grow_vertical = GROW_DIRECTION_BEGIN
	_ride_p.offset_top = -176
	_ride_p.offset_bottom = -176
	_ride_l = RichTextLabel.new()
	_ride_l.bbcode_enabled = true
	_ride_l.fit_content = true
	_ride_l.scroll_active = false
	_ride_l.custom_minimum_size = Vector2(380, 0)
	_ride_l.add_theme_font_size_override("normal_font_size", 19)
	_ride_l.add_theme_font_size_override("bold_font_size", 22)
	_ride_l.add_theme_font_override("bold_font", Style.font(true))
	_ride_p.add_child(_ride_l)
	_ride_p.visible = false
	add_child(_ride_p)
	# subtitles
	_sub.add_theme_stylebox_override("panel", Style.box(Color(0, 0, 0, 0.62), 10, Color(0, 0, 0, 0), 14))
	_place(_sub, PRESET_CENTER_BOTTOM, Vector2(0, 0), Vector2.ZERO)
	_sub.offset_top = -268
	_sub.offset_bottom = -210
	_sub.grow_horizontal = GROW_DIRECTION_BOTH
	_sub.grow_vertical = GROW_DIRECTION_BEGIN
	var sv := VBoxContainer.new()
	sv.add_theme_constant_override("separation", 2)
	_sub_who = Style.label("", 17, Style.GOLD, true)
	_sub_text = Style.label("", 26)
	for l: Label in [_sub_who, _sub_text]:
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		sv.add_child(l)
	_sub.add_child(sv)
	_sub.visible = false
	add_child(_sub)
	# contextual action
	_hint.add_theme_stylebox_override("panel", Style.box(Color(0.03, 0.04, 0.06, 0.88), 24, Style.GOLD, 12, 2))
	_place(_hint, PRESET_CENTER_BOTTOM, Vector2.ZERO, Vector2.ZERO)
	_hint.offset_top = -200
	_hint.offset_bottom = -150
	_hint.grow_horizontal = GROW_DIRECTION_BOTH
	_hint_l = Style.label("", 22, Style.TEXT, true)
	_hint.add_child(_hint_l)
	add_child(_hint)
	# notices
	_place(_toasts, PRESET_TOP_RIGHT, Vector2(-544, 24), Vector2(520, 0))
	_toasts.alignment = BoxContainer.ALIGNMENT_BEGIN
	_toasts.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(_toasts)
	# phone
	_offer.add_theme_stylebox_override("panel", Style.box(Color(0.96, 0.97, 0.98), 22, Color(0.02, 0.02, 0.03), 20, 6))
	_place(_offer, PRESET_CENTER_RIGHT, Vector2(-404, -280), Vector2(380, 0))
	_offer_box = VBoxContainer.new()
	_offer.add_child(_offer_box)
	_offer.visible = false
	add_child(_offer)
	_receipt.add_theme_stylebox_override("panel", Style.box(Color(0.97, 0.965, 0.94), 4, Color(0, 0, 0, 0.2), 22))
	_place(_receipt, PRESET_CENTER_RIGHT, Vector2(-404, -300), Vector2(380, 0))
	_receipt.visible = false
	add_child(_receipt)
	s.said.connect(_said)
	s.notice.connect(toast)
	s.offered.connect(_show_offer)
	s.offer_closed.connect(func() -> void: _offer.visible = false)
	s.receipt.connect(_show_receipt)
	s.crash.connect(func(v: float) -> void: _flash = clampf(v * 0.06, 0.1, 0.5))
	Game.money_changed.connect(_money)


func _exit_tree() -> void:
	if Game.money_changed.is_connected(_money):
		Game.money_changed.disconnect(_money)


static func _place(c: Control, preset: int, off: Vector2, sz: Vector2) -> void:
	c.set_anchors_preset(preset as LayoutPreset)
	c.offset_left = off.x
	c.offset_top = off.y
	c.offset_right = off.x + sz.x
	c.offset_bottom = off.y + sz.y


func _money(d: int, why: String) -> void:
	_gain = 4.0
	_gain_text = ("+" if d >= 0 else "") + Style.yen(d) + "  " + why
	_gain_c = Style.GREEN if d >= 0 else Style.RED


func toast(text: String, tone := "info") -> void:
	var c: Color = {"info": Style.BLUE, "good": Style.GREEN, "bad": Style.RED, "money": Style.GOLD}[tone]
	var p := PanelContainer.new()
	var b := Style.box(Style.BG, 8, Color(0, 0, 0, 0), 12, 0)
	b.border_color = c
	b.border_width_left = 5
	p.add_theme_stylebox_override("panel", b)
	var l := Style.label(text, 19)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size.x = 490
	p.add_child(l)
	_toasts.add_child(p)
	while _toasts.get_child_count() > 5:
		_toasts.get_child(0).free()
	var tw := p.create_tween()
	tw.tween_interval(6.0)
	tw.tween_property(p, "modulate:a", 0.0, 0.6)
	tw.tween_callback(p.queue_free)


func _said(who: String, line: Dictionary) -> void:
	_sub_who.text = who
	_sub_text.text = "「%s」" % line.ja if Settings.lang == "ja" else "「%s」\n%s" % [line.ja, line.zh]
	_sub.visible = true
	_sub.reset_size()
	_sub_t = 5.0


func _show_offer(r: Ride) -> void:
	for c in _offer_box.get_children():
		c.queue_free()
	var ink := Color(0.10, 0.12, 0.16)
	var app := r.source == "app"
	var head := Style.label("HAYATE  " + Settings.t("新订单", "配車依頼") if app else Settings.t("公司无线调度", "無線配車（予約）"), 22, Color(0.0, 0.50, 0.42) if app else Color(0.45, 0.2, 0.7), true)
	_offer_box.add_child(head)
	_offer_box.add_child(Style.label(Settings.t("上车点", "お迎え先"), 15, Color(0.45, 0.48, 0.52)))
	var l := Style.label(r.from_name, 23, ink, true)
	l.autowrap_mode = TextServer.AUTOWRAP_ARBITRARY
	l.custom_minimum_size.x = 330
	_offer_box.add_child(l)
	_offer_box.add_child(Style.label(Settings.t("距离约 %s", "約 %s 先") % Style.km(r.pickup_m), 18, ink))
	_offer_box.add_child(Style.label(Settings.t("目的地", "目的地"), 15, Color(0.45, 0.48, 0.52)))
	var d := Style.label(r.dest_name, 20, ink, true)
	d.autowrap_mode = TextServer.AUTOWRAP_ARBITRARY
	d.custom_minimum_size.x = 330
	_offer_box.add_child(d)
	var row := HBoxContainer.new()
	row.add_child(Style.label(Settings.t("预估 ", "見積 ") + Style.yen(r.estimate + int(shift.meter.tariff.pickup_yen if app else shift.meter.tariff.reserve_yen)), 26, Color(0.85, 0.25, 0.10), true))
	row.add_child(Style.label("%s · %s" % [Style.km(r.direct), Settings.pick(Ride.PAY[r.pay])], 16, Color(0.4, 0.43, 0.47)))
	_offer_box.add_child(row)
	var bar := ProgressBar.new()
	bar.max_value = 15.0
	bar.show_percentage = false
	bar.custom_minimum_size.y = 8
	_offer_box.add_child(bar)
	_offer.set_meta("bar", bar)
	_offer_box.add_child(Style.label("[%s] %s　　[%s] %s" % [Controls.glyph("accept"), Settings.t("接单", "受ける"), Controls.glyph("reject"), Settings.t("拒绝", "断る")], 20, ink, true))
	_receipt.visible = false
	_offer.visible = true
	_offer.reset_size()


func _show_receipt(r: Ride) -> void:
	for c in _receipt.get_children():
		c.free()
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 5)
	var ink := Color(0.13, 0.13, 0.15)
	var jp: Font = load("res://assets/fonts/NotoSansJP_700Bold.ttf")
	var t := Style.label("領 収 書", 27, ink)
	t.add_theme_font_override("font", jp)
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	v.add_child(t)
	var rows: Array = [[Settings.t("车费", "運賃"), Style.yen(shift.meter.metered())]]
	for k: String in shift.meter.extras:
		rows.append([k, Style.yen(shift.meter.extras[k])])
	rows.append([Settings.t("里程", "走行距離"), "%.2f km" % (r.driven / 1000.0)])
	rows.append([Settings.t("支付", "支払方法"), Settings.pick(Ride.PAY[r.pay])])
	if r.has_meta("fee") and int(r.get_meta("fee")):
		rows.append([Settings.t("手续费", "決済手数料"), "-" + Style.yen(r.get_meta("fee"))])
	if r.tip:
		rows.append([Settings.t("小费", "心付け"), Style.yen(r.tip)])
	for q: Array in rows:
		v.add_child(_row(q[0], q[1], ink, 18))
	v.add_child(HSeparator.new())
	v.add_child(_row(Settings.t("合计", "合計"), Style.yen(r.fare), ink, 28))
	v.add_child(HSeparator.new())
	var st := Style.label("%s  %.1f" % [Style.stars(r.stars), r.stars], 25, Color(0.85, 0.52, 0.02), true)
	st.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	v.add_child(st)
	var why := {"smooth": ["行驶平稳", "なめらかな運転"], "rough": ["驾驶颠簸", "乱暴な運転"], "detour": ["绕路", "遠回り"], "dirty": ["车辆脏", "車が汚い"], "late": ["接驾迟到", "お迎えの遅れ"],
		"car": ["车辆舒适", "快適な車"], "time": ["时间", "所要時間"], "danger": ["危险驾驶", "危険運転"], "crash": ["碰撞", "接触事故"], "meter": ["忘开计价器", "メーター入れ忘れ"], "place": ["停车位置", "停車位置"]}
	for k: String in r.notes:
		if why.has(k) and absf(r.notes[k]) >= 0.05:
			var n: float = r.notes[k]
			v.add_child(_row(Settings.t(why[k][0], why[k][1]), "%+.1f" % n, Color(0.1, 0.5, 0.25) if n > 0.0 else Color(0.75, 0.15, 0.1), 16))
	_receipt.add_child(v)
	_receipt.visible = true
	_receipt.modulate.a = 1.0
	_receipt.reset_size()
	_receipt_t = 8.0


static func _row(a: String, b: String, c: Color, size: int) -> HBoxContainer:
	var h := HBoxContainer.new()
	var l := Style.label(a, size, c)
	l.size_flags_horizontal = SIZE_EXPAND_FILL
	h.add_child(l)
	h.add_child(Style.label(b, size, c, true))
	return h


func _process(dt: float) -> void:
	if shift == null or not shift.ready_to_drive:
		return
	_sub_t -= dt
	if _sub_t <= 0.0:
		_sub.visible = false
	_receipt_t -= dt
	if _receipt_t < 0.6 and _receipt.visible:
		_receipt.modulate.a = maxf(_receipt_t / 0.6, 0.0)
		_receipt.visible = _receipt_t > 0.0
	_gain -= dt
	_flash = move_toward(_flash, 0.0, dt)
	var tr := shift.tired()
	_tired.color = Color(0.4, 0.0, 0.0, _flash) if _flash > 0.0 else Color(0, 0, 0, tr * (0.35 + 0.3 * sin(Time.get_ticks_msec() * 0.0012)))
	if _offer.visible and shift.offer:
		(_offer.get_meta("bar") as ProgressBar).value = shift.offer_t
	_ride_card()
	_hints()
	_top.queue_redraw()
	_dash.queue_redraw()
	_marks.queue_redraw()
	(map.get_meta("strip") as Control).queue_redraw()


func _ride_card() -> void:
	var r := shift.ride
	_ride_p.visible = r != null
	if r == null:
		return
	var t := ""
	var P := Shift.Phase
	var gold := Style.GOLD.to_html(false)
	if shift.phase in [P.TO_PICKUP, P.WAIT_PAX]:
		t = "[color=#%s]%s[/color]\n[b]%s[/b]\n" % [gold, Settings.t("接驾中", "お迎え中"), r.from_name]
		var m := int(r.due)
		t += (Settings.t("约定时间剩余 %d:%02d", "到着予定まで %d:%02d") % [m / 60, m % 60]) if m >= 0 else "[color=#f55]" + Settings.t("已迟到 %d:%02d", "%d:%02d 遅れています") % [-m / 60, -m % 60] + "[/color]"
	else:
		t = "[color=#%s]%s[/color]  ×%d\n[b]%s[/b]" % [gold, r.type_name(), r.seats, r.dest_name]
		if shift.nav.active:
			t += "\n%s %s" % [Settings.t("剩余", "残り"), Style.km(shift.nav.left)]
		var mood := clampf(5.0 - minf(r.discomfort * 0.8, 2.4), 1.0, 5.0)
		for k: String in r.notes:
			mood += r.notes[k]
		mood = clampf(mood, 1.0, 5.0)
		t += "   [color=#%s]%s[/color]" % [gold, Style.stars(mood)]
	if _ride_l.text != t:
		_ride_l.text = t
		_ride_p.reset_size()


func _hints() -> void:
	var t := ""
	var c := shift.car
	var P := Shift.Phase
	match shift.assist_hint:
		"door_open": t = "[%s] %s" % [Controls.glyph("door"), Settings.t("打开自动门", "自動ドアを開ける")]
		"meter": t = "[%s] %s" % [Controls.glyph("meter"), Settings.t("启动计价器（賃走）", "メーターを「賃走」に")]
		"pay": t = "[%s] %s" % [Controls.glyph("meter"), Settings.t("停表结算（支払）", "メーターを「支払」に")]
	if t == "" and shift.busy == "fuel":
		t = Settings.t("加注中… ", "給油中… ") + "%d%%" % int(c.fuel / float(c.data.tank) * 100.0)
	elif t == "" and shift.busy == "rest":
		t = Settings.t("休息中…", "休憩中…")
	elif t == "" and shift.offer == null and shift.near_poi:
		var g := Controls.glyph("accept")
		match shift.near_poi.k:
			"fuel": t = "[%s] %s　%s ¥%d/L" % [g, Settings.t("加注燃料", "給油する"), "LPG" if c.data.fuel == "lpg" else Settings.t("汽油", "レギュラー"), Catalog.FUEL_PRICE[c.data.fuel]]
			"conveni": t = "[%s] %s" % [g, Settings.t("在便利店休息 30 分钟", "コンビニで30分休憩")]
			"garage": t = "[%s] %s" % [g, Settings.t("入库收车，结算今天的营业", "入庫して本日の営業を終える")]
	if t == "" and shift.phase == P.CRUISE:
		if shift.meter.state == Meter.State.OFF:
			t = "[%s] %s" % [Controls.glyph("meter"), Settings.t("切换到「空車」开始揽客", "「空車」にして営業開始")]
		elif shift.queue > 0:
			t = Settings.t("候客中，前面还有 %d 辆", "付け待ち　前に %d 台") % shift.queue
		else:
			for x in shift.hailers:
				if x.state == Shift.Look.STAND and x.pos.distance_to(c.global_position) < 90.0 and (x.pos - c.global_position).dot(c.forward()) > -8.0:
					t = Settings.t("前方有乘客招手，靠边停车", "前方でお客様が手を挙げています。左に寄せて停車")
					break
	_hint.visible = t != ""
	if _hint_l.text != t:
		_hint_l.text = t
		_hint.reset_size()


func _draw_nav(c: Control) -> void:
	var w := c.size.x
	var h := c.size.y
	Cabin.draw_turn(c, shift, Rect2(3, 3, w - 6, 62), 1.0)
	c.draw_rect(Rect2(3, h - 37, w - 6, 34), Color(0.02, 0.025, 0.035, 0.82))
	var f := Style.font(true)
	c.draw_string(f, Vector2(16, h - 13), shift.loc.road() if shift.loc.road() else "—", HORIZONTAL_ALIGNMENT_LEFT, 250, 18, Style.TEXT)
	if shift.nav.active:
		var eta: float = Game.p.hour + shift.nav.left / 6.5 * Settings.time_scale / 3600.0
		c.draw_string(f, Vector2(w - 216, h - 13), "%s  %s" % [Style.km(shift.nav.left), Style.clock(eta)], HORIZONTAL_ALIGNMENT_RIGHT, 200, 18, Color(0.5, 0.85, 1.0))


func _draw_marks() -> void:
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return
	var f := Style.font(true)
	var pts: Array[Array] = []
	if shift.phase == Shift.Phase.CRUISE and shift.meter.state == Meter.State.VACANT:
		for x in shift.hailers:
			if x.state == Shift.Look.STAND and x.fig.position.distance_to(shift.car.global_position) < 100.0:
				pts.append([x.fig.position + Vector3(0, 2.15, 0), Style.GOLD, "手"])
	elif shift.pax and shift.pax.visible and shift.phase in [Shift.Phase.TO_PICKUP, Shift.Phase.WAIT_PAX]:
		pts.append([shift.pax.position + Vector3(0, 2.15, 0), Style.BLUE, "客"])
	if shift.nav.active and shift.nav.target.distance_to(shift.car.global_position) < 220.0 and shift.phase in [Shift.Phase.DRIVE, Shift.Phase.METER, Shift.Phase.TO_PICKUP]:
		pts.append([shift.nav.target + Vector3(0, 2.6, 0), Style.RED, "着" if shift.phase != Shift.Phase.TO_PICKUP else "迎"])
	for p: Array in pts:
		if cam.is_position_behind(p[0]):
			continue
		var q := cam.unproject_position(p[0])
		_marks.draw_colored_polygon(PackedVector2Array([q + Vector2(0, 4), q + Vector2(-9, -10), q + Vector2(9, -10)]), p[1])
		_marks.draw_circle(q + Vector2(0, -24), 17, p[1])
		_marks.draw_string(f, q + Vector2(-17, -17), p[2], HORIZONTAL_ALIGNMENT_CENTER, 34, 20, Color(0.05, 0.05, 0.07))
		_marks.draw_string(f, q + Vector2(-50, -48), "%d m" % int((p[0] as Vector3).distance_to(shift.car.global_position)), HORIZONTAL_ALIGNMENT_CENTER, 100, 16, Color.WHITE)


func _draw_top() -> void:
	var c := _top
	var f := Style.font(true)
	var g := Style.font()
	c.draw_style_box(Style.box(Style.BG, 12, Style.LINE), Rect2(24, 24, 410, 96))
	c.draw_string(f, Vector2(42, 74), Style.clock(Game.p.hour), HORIZONTAL_ALIGNMENT_LEFT, -1, 42, Style.TEXT)
	c.draw_string(g, Vector2(42, 104), Game.date_text(), HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Style.DIM)
	var rain := shift.city.sky.rain_now
	var sky := Settings.t("雨", "雨") if rain > 0.1 else (Settings.t("阴", "曇り") if shift.city.sky.cloud > 0.7 else Settings.t("晴", "晴れ"))
	c.draw_string(g, Vector2(134, 104), sky, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Style.BLUE if rain > 0.1 else Style.DIM)
	c.draw_line(Vector2(192, 38), Vector2(192, 106), Style.LINE, 1.0)
	c.draw_string(g, Vector2(208, 54), Settings.t("今日营业额", "本日の営収"), HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Style.DIM)
	c.draw_string(f, Vector2(208, 82), Style.yen(Game.today.sales), HORIZONTAL_ALIGNMENT_LEFT, -1, 26, Style.GOLD)
	c.draw_string(g, Vector2(208, 106), "%s %d　★%.1f" % [Settings.t("趟数", "回数"), Game.today.trips, Game.rating()], HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Style.DIM)
	c.draw_string(g, Vector2(312, 54), Settings.t("所持金", "所持金"), HORIZONTAL_ALIGNMENT_RIGHT, 106, 15, Style.DIM)
	c.draw_string(f, Vector2(300, 82), Style.yen(Game.p.cash), HORIZONTAL_ALIGNMENT_RIGHT, 118, 18, Style.TEXT if Game.p.cash >= 0 else Style.RED)
	if _gain > 0.0:
		c.draw_string(f, Vector2(30, 150), _gain_text, HORIZONTAL_ALIGNMENT_LEFT, -1, 22, Color(_gain_c, clampf(_gain, 0.0, 1.0)))


func _draw_dash() -> void:
	var c := _dash
	var car := shift.car
	var f := Style.font(true)
	var W := c.size.x
	var H := c.size.y
	# meter
	c.draw_style_box(Style.box(Color(0.01, 0.01, 0.012), 10, Color(1, 1, 1, 0.18), 0, 2), Rect2(24, H - 160, 416, 136))
	c.draw_set_transform(Vector2(28, H - 156))
	Cabin.draw_meter(c, shift, Vector2(408, 128))
	c.draw_set_transform(Vector2.ZERO)
	# speed cluster
	var o := Vector2(W * 0.5, H - 84)
	c.draw_style_box(Style.box(Style.BG, 16, Style.LINE), Rect2(o.x - 250, o.y - 56, 500, 116))
	var v := absf(car.speed) * 3.6
	var over := v - shift.loc.limit
	c.draw_string(f, o + Vector2(-90, 22), str(int(v + 0.3)), HORIZONTAL_ALIGNMENT_CENTER, 180, 64, Style.RED if over > 15.0 else (Style.GOLD if over > 5.0 else Style.TEXT))
	c.draw_string(Style.font(), o + Vector2(-90, 46), "km/h", HORIZONTAL_ALIGNMENT_CENTER, 180, 16, Style.DIM)
	# limit sign
	var l := o + Vector2(-142, 0)
	c.draw_circle(l, 34, Color.WHITE)
	c.draw_arc(l, 29, 0, TAU, 40, Color(0.82, 0.08, 0.08), 8.0, true)
	c.draw_string(f, l + Vector2(-34, 10), str(int(shift.loc.limit)), HORIZONTAL_ALIGNMENT_CENTER, 68, 28, Color(0.05, 0.15, 0.5))
	# gear, lamps
	c.draw_string(f, o + Vector2(100, 14), "PRND"[car.gear], HORIZONTAL_ALIGNMENT_CENTER, 50, 46, Style.BLUE if car.gear == PlayerCar.Gear.D else Style.GOLD)
	c.draw_circle(o + Vector2(174, -22), 9, [Color(1, 1, 1, 0.12), Style.GREEN, Style.BLUE][car.head])
	c.draw_string(Style.font(), o + Vector2(188, -16), [Settings.t("灯关", "消灯"), Settings.t("近光", "ロー"), Settings.t("远光", "ハイ")][car.head], HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Style.DIM)
	for k in [-1, 1]:
		var on := car.blink_on and car.blinker in [k, 2]
		var q := o + Vector2(k * 214, 34) if k < 0 else o + Vector2(226, 34)
		q.y = o.y + 32
		c.draw_colored_polygon(PackedVector2Array([q + Vector2(k * 16, 0), q + Vector2(0, -13), q + Vector2(0, -5), q + Vector2(-k * 12, -5), q + Vector2(-k * 12, 5), q + Vector2(0, 5), q + Vector2(0, 13)]), Style.GREEN if on else Color(1, 1, 1, 0.12))
	# fuel
	var fu := car.fuel / float(car.data.tank)
	c.draw_rect(Rect2(o.x + 100, o.y + 28, 92, 9), Color(1, 1, 1, 0.12))
	c.draw_rect(Rect2(o.x + 100, o.y + 28, 92 * fu, 9), Style.RED if fu < 0.15 else Style.GREEN)
	if car.damage > 0.02:
		c.draw_rect(Rect2(o.x + 100, o.y + 42, 92 * (1.0 - car.damage), 5), Style.GOLD)
	# comfort needle while somebody is on board
	if shift.ride and shift.phase >= Shift.Phase.METER and shift.phase <= Shift.Phase.STOPPED:
		var r := o + Vector2(-214, -12)
		c.draw_arc(r, 24, 0, TAU, 32, Color(1, 1, 1, 0.2), 1.5, true)
		c.draw_arc(r, 24 * 0.26 / 0.45, 0, TAU, 32, Color(Style.GREEN, 0.5), 1.5, true)
		var p := Vector2(-car.accel.x, car.accel.y) / 0.45
		var bad := p.length() > 0.58
		c.draw_circle(r + p.limit_length(1.0) * 24, 6, Style.RED if bad else Style.GREEN)
