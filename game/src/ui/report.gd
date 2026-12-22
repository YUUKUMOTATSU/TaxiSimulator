class_name ReportScreen
extends Screen
## Daily report after a duty (日報).
signal closed


func setup(r: Dictionary) -> void:
	backdrop("", 0.96)
	var p := PanelContainer.new()
	p.add_theme_stylebox_override("panel", Style.box(Color(0.97, 0.965, 0.94), 6, Color(0, 0, 0, 0.3), 44))
	p.set_anchors_preset(PRESET_CENTER)
	p.grow_horizontal = GROW_DIRECTION_BOTH
	p.grow_vertical = GROW_DIRECTION_BOTH
	var v := VBoxContainer.new()
	v.custom_minimum_size.x = 640
	v.add_theme_constant_override("separation", 7)
	var ink := Color(0.12, 0.12, 0.15)
	var t := Style.label("乗 務 日 報", 38, ink)
	t.add_theme_font_override("font", load("res://assets/fonts/NotoSansJP_700Bold.ttf"))
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	v.add_child(t)
	v.add_child(HSeparator.new())
	var g := func(a: String, b: String, c := ink, s := 21) -> void: v.add_child(Hud._row(a, b, c, s))
	g.call(Settings.t("乘务时间", "乗務時間"), "%.1f h" % r.hours)
	g.call(Settings.t("载客趟数", "実車回数"), "%d" % r.trips)
	g.call(Settings.t("行驶／载客里程", "走行／実車距離"), "%.1f / %.1f km　(%.0f%%)" % [r.km, r.paid_km, r.paid_km / maxf(r.km, 0.1) * 100.0])
	g.call(Settings.t("营业额", "営業収入"), Style.yen(r.sales), Color(0.7, 0.35, 0.0), 28)
	v.add_child(HSeparator.new())
	var red := Color(0.7, 0.12, 0.1)
	if r.wage or not Game.owner():
		g.call(Settings.t("提成（税前营业额 55%）", "歩合給（税抜営収の55%）"), Style.yen(r.wage))
	if r.tips:
		g.call(Settings.t("小费", "心付け"), Style.yen(r.tips))
	if r.fuel:
		g.call(Settings.t("燃料费", "燃料代"), "-" + Style.yen(r.fuel), red)
	if r.tolls:
		g.call(Settings.t("过路费", "通行料"), "-" + Style.yen(r.tolls), red)
	if r.insurance:
		g.call(Settings.t("保险与组合费", "保険・組合費"), "-" + Style.yen(r.insurance), red)
	if r.fines:
		g.call(Settings.t("交通罚款", "反則金"), "-" + Style.yen(r.fines), red)
	for s: Array in r.staff:
		g.call("%s　%s" % [s[0], Settings.t("营业额 ", "営収 ") + Style.yen(s[1])], ("+" if s[2] >= 0 else "") + Style.yen(s[2]), Color(0.1, 0.45, 0.2), 18)
	if r.interest:
		g.call(Settings.t("贷款利息", "支払利息"), "-" + Style.yen(r.interest), red)
	if r.suspended:
		g.call(Settings.t("违章累计 6 分，驾照停止 %d 天，讲习费", "累積6点　免許停止 %d 日、講習") % r.suspended, "-" + Style.yen(r.course), red, 19)
	if r.has("cleared"):
		g.call(Settings.t("连续 5 次无违章，扣分清零", "無違反5乗務　違反点数リセット"), "✓", Color(0.1, 0.45, 0.2), 19)
	v.add_child(HSeparator.new())
	g.call(Settings.t("存款余额", "預金残高"), Style.yen(Game.p.cash), ink, 26)
	v.add_child(spacer(10))
	var b := Style.button(Settings.t("回到营业所", "営業所へ"), func() -> void:
		closed.emit()
		queue_free(), 24)
	b.add_theme_color_override("font_color", ink)
	b.add_theme_color_override("font_hover_color", Color(0.6, 0.3, 0.0))
	b.add_theme_color_override("font_focus_color", ink)
	b.add_theme_stylebox_override("normal", Style.box(Color(0, 0, 0, 0.06), 8, Color(0, 0, 0, 0.2), 12))
	b.add_theme_stylebox_override("hover", Style.box(Color(0, 0, 0, 0.12), 8, Color(0, 0, 0, 0.3), 12))
	v.add_child(b)
	p.add_child(v)
	add_child(p)
	focus_first.call_deferred(p)
