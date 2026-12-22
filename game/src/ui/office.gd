class_name OfficeScreen
extends Screen
## The depot between duties: start a shift, cars, business, bank and records.
signal go(what: String, arg: String)

var _show: Showroom
var _tabs := TabContainer.new()
var _head := HBoxContainer.new()
var _msg: Label
var _pick := ""
var _paint := {}


func _ready() -> void:
	backdrop("", 1.0)
	_show = Showroom.new()
	_show.set_anchors_preset(PRESET_FULL_RECT)
	_show.anchor_left = 0.52
	_show.offset_top = 90
	add_child(_show)
	_show.show_car(Game.car().id, Game.car().livery, int(Game.car().plate))
	Hud._place(_head, PRESET_TOP_WIDE, Vector2(50, 24), Vector2.ZERO)
	_head.offset_right = -50
	_head.offset_bottom = 84
	add_child(_head)
	_tabs.anchor_right = 0.52
	_tabs.anchor_bottom = 1.0
	_tabs.offset_left = 50
	_tabs.offset_top = 104
	_tabs.offset_right = -10
	_tabs.offset_bottom = -40
	add_child(_tabs)
	_msg = Style.label("", 20, Style.GOLD, true)
	Hud._place(_msg, PRESET_BOTTOM_RIGHT, Vector2(-820, -64), Vector2(770, 30))
	_msg.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(_msg)
	refresh()


func _unhandled_input(e: InputEvent) -> void:
	if e.is_action_pressed("blink_right"):
		_tabs.current_tab = (_tabs.current_tab + 1) % _tabs.get_tab_count()
		focus_first(_tabs.get_current_tab_control())
	elif e.is_action_pressed("blink_left"):
		_tabs.current_tab = posmod(_tabs.current_tab - 1, _tabs.get_tab_count())
		focus_first(_tabs.get_current_tab_control())


func say(t: String) -> void:
	_msg.text = t


func refresh() -> void:
	for c in _head.get_children():
		c.queue_free()
	var p := Game.p
	_head.add_child(Style.label(TitleScreen.region_name(p.region) + Settings.t(" 营业所", " 営業所"), 34, Style.TEXT, true))
	var sp := Control.new()
	sp.size_flags_horizontal = SIZE_EXPAND_FILL
	_head.add_child(sp)
	for q: Array in [[p.name, Game.rank_name()], [Game.date_text(), Style.clock(p.hour)], ["★ %.2f" % Game.rating(), Settings.t("评分", "評価")], [Style.yen(p.cash), Settings.t("存款", "預金")]]:
		var v := VBoxContainer.new()
		v.add_theme_constant_override("separation", 0)
		v.custom_minimum_size.x = 170
		v.add_child(Style.label(str(q[0]), 24, Style.GOLD if str(q[0]).begins_with("¥") else Style.TEXT, true))
		v.add_child(Style.label(str(q[1]), 15, Style.DIM))
		_head.add_child(v)
	var cur := maxi(_tabs.current_tab, 0)
	for c in _tabs.get_children():
		_tabs.remove_child(c)
		c.queue_free()
	_page(Settings.t("出勤", "乗務"), _duty)
	_page(Settings.t("车辆", "車両"), _cars)
	_page(Settings.t("经营", "経営"), _business)
	_page(Settings.t("银行", "銀行"), _bank)
	_page(Settings.t("业绩", "成績"), _records)
	_tabs.current_tab = cur
	focus_first.call_deferred(_tabs.get_child(cur))


func _page(title: String, f: Callable) -> void:
	var s := ScrollContainer.new()
	s.name = title
	s.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	s.follow_focus = true
	var v := VBoxContainer.new()
	v.size_flags_horizontal = SIZE_EXPAND_FILL
	s.add_child(v)
	_tabs.add_child(s)
	f.call(v)


func _card(v: Container) -> VBoxContainer:
	var p := PanelContainer.new()
	p.add_theme_stylebox_override("panel", Style.box(Color(1, 1, 1, 0.035), 12, Style.LINE, 18))
	var b := VBoxContainer.new()
	b.add_theme_constant_override("separation", 6)
	p.add_child(b)
	v.add_child(p)
	return b


func _text(v: Container, t: String, size := 18, c := Style.DIM) -> void:
	var l := Style.label(t, size, c)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	v.add_child(l)


# --------------------------------------------------------------------- pages
func _duty(v: VBoxContainer) -> void:
	var p := Game.p
	var b := _card(v)
	b.add_child(Style.label(Settings.t("下一次乘务", "次の乗務"), 26, Style.TEXT, true))
	var w := Game.weather(p.day, 12.0)
	var w2 := Game.weather(p.day, 20.0)
	var sky := func(x: Vector2) -> String: return Settings.t("雨", "雨") if x.y > 0.1 else (Settings.t("阴", "曇り") if x.x > 0.7 else Settings.t("晴", "晴れ"))
	_text(b, "%s　%s %s／%s %s" % [Game.date_text(), Settings.t("白天", "昼"), sky.call(w), Settings.t("晚上", "夜"), sky.call(w2)], 20, Style.TEXT)
	_text(b, Settings.t("隔日勤务：从早上出库，到次日凌晨 1 点前后回库。随时可以回营业所收车。", "隔日勤務。朝に出庫し、翌1時ごろ帰庫。いつでも営業所に戻って終業できます。"))
	var h := HBoxContainer.new()
	for t: Array in [[7.0, Settings.t("早班 7:00", "朝 7:00")], [12.0, Settings.t("午班 12:00", "昼 12:00")], [17.0, Settings.t("傍晚 17:00", "夕 17:00")], [21.0, Settings.t("夜班 21:00", "夜 21:00")]]:
		h.add_child(Style.button(t[1], func() -> void:
			if Game.owner() and p.car < 0:
				say(Settings.t("先在“车辆”里买一辆车", "先に「車両」で車を購入してください"))
				return
			p.hour = t[0]
			go.emit("drive", p.region)))
	b.add_child(h)
	var c := _card(v)
	var car := Game.car()
	c.add_child(Style.label(Settings.t("今日用车：", "本日の車両: ") + Catalog.car_name(car.id), 22, Style.TEXT, true))
	_text(c, "%s %d%%　%s %d%%　%s %d km" % [Settings.t("燃料", "燃料"), int(car.fuel * 100), Settings.t("车况", "車両状態"), int((1.0 - car.damage) * 100), Settings.t("里程", "走行"), int(car.odo)])
	var r := _card(v)
	r.add_child(Style.label(Settings.t("营业区域", "営業区域"), 22, Style.TEXT, true))
	_text(r, Settings.t("日本的出租车只能在许可的营业区域内揽客。可以调动到另一座城市的营业所。", "タクシーは許可された営業区域でのみ乗車を受けられます。別の営業所へ異動できます。"))
	var row := HBoxContainer.new()
	for x in MapPack.available():
		var t: Dictionary = Meter.tariffs()[x]
		var bt := Style.button("%s\n%s ¥%d/%.2f km" % [TitleScreen.region_name(x), Settings.t("起步", "初乗"), t.base_yen, t.base_m / 1000.0], func() -> void:
			_move(x), 19)
		bt.disabled = x == p.region
		row.add_child(bt)
	r.add_child(row)
	_text(v, Settings.t("操作：%s 油门 · %s 刹车 · %s 计价器 · %s 接单 · %s 切换视角 · %s 地图。完整键位在设置里。", "操作: %s アクセル · %s ブレーキ · %s メーター · %s 受注 · %s 視点 · %s 地図。全キーは設定にあります。") % [
		Controls.glyph("throttle"), Controls.glyph("brake"), Controls.glyph("meter"), Controls.glyph("accept"), Controls.glyph("camera"), Controls.glyph("map")], 17)
	var bar := HBoxContainer.new()
	bar.add_child(Style.button(Settings.t("设置", "設定"), func() -> void: go.emit("settings", "")))
	bar.add_child(Style.button(Settings.t("保存并返回标题", "保存してタイトルへ"), func() -> void:
		Game.save()
		go.emit("title", "")))
	v.add_child(bar)


func _move(x: String) -> void:
	var known: bool = x in Game.p.offices or not Game.owner()
	var act := func() -> void:
		if not known:
			if Game.p.cash < Game.GARAGE_COST:
				say(Settings.t("资金不足", "資金が足りません"))
				return
			Game.pay(-Game.GARAGE_COST, Settings.t("开设营业所", "営業所開設"))
			Game.p.offices.append(x)
		Game.p.region = x
		Game.save()
		refresh()
	if known:
		act.call()
	else:
		Screen.ask(self, Settings.t("在%s开设营业所需要 %s，确定吗？", "%sに営業所を開設します（%s）。よろしいですか？") % [TitleScreen.region_name(x), Style.yen(Game.GARAGE_COST)], act)


func _cars(v: VBoxContainer) -> void:
	var p := Game.p
	if Game.owner():
		for i in p.cars.size():
			var c: Dictionary = p.cars[i]
			var b := _card(v)
			var used: String = Settings.t("（自用）", "（自分用）") if i == p.car else ""
			for s: Dictionary in p.staff:
				if int(s.car) == i:
					used = "（%s）" % s.name
			b.add_child(Style.label(Catalog.car_name(c.id) + used, 22, Style.GOLD if i == p.car else Style.TEXT, true))
			_text(b, "%s %d%%　%s %d%%　%d km" % [Settings.t("燃料", "燃料"), int(c.fuel * 100), Settings.t("车况", "状態"), int((1.0 - c.damage) * 100), int(c.odo)])
			var h := HBoxContainer.new()
			h.add_child(Style.button(Settings.t("查看", "見る"), func() -> void: _show.show_car(c.id, c.livery, int(c.plate), 3), 18))
			if i != p.car and used == "":
				h.add_child(Style.button(Settings.t("自用", "乗務に使う"), func() -> void:
					p.car = i
					Game.save()
					refresh(), 18))
			if c.damage > 0.005:
				h.add_child(Style.button(Settings.t("修理 ", "修理 ") + Style.yen(Game.repair_cost(c)), func() -> void:
					Game.service(c)
					refresh(), 18))
			if c.dirt > 0.15:
				h.add_child(Style.button(Settings.t("洗车 ¥800", "洗車 ¥800"), func() -> void:
					Game.wash(c)
					refresh(), 18))
			if used == "":
				h.add_child(Style.button(Settings.t("出售 ", "売却 ") + Style.yen(Game.resale(c)), func() -> void:
					Screen.ask(self, Settings.t("确定出售 %s？", "%s を売却しますか？") % Catalog.car_name(c.id), func() -> void:
						Game.sell_car(i)
						refresh()), 18))
			b.add_child(h)
	else:
		_text(v, Settings.t("现在开的是公司车，燃料、保险、维修都由公司负担。独立后可以购买自己的车。", "会社の車両に乗務しています。燃料・保険・整備は会社負担。独立すると自分の車を購入できます。"))
		var rk := Game.rank()
		var h := HBoxContainer.new()
		for x: Array in [["jpntaxi", 0], ["comfort", 0], ["crown", 2]]:
			var b := Style.button(Catalog.car_name(x[0]), func() -> void:
				p.lent.id = x[0]
				p.lent.livery = Catalog.CARS[x[0]].livery[0]
				_show.show_car(p.lent.id, p.lent.livery, int(p.lent.plate))
				Game.save()
				refresh(), 18)
			b.disabled = rk < x[1]
			b.tooltip_text = Settings.t("需要：", "必要: ") + Settings.pick(Game.RANKS[x[1]][1])
			h.add_child(b)
		v.add_child(Style.label(Settings.t("更换公司车", "担当車の変更"), 20, Style.TEXT, true))
		v.add_child(h)
	v.add_child(Style.label(Settings.t("经销商", "ディーラー"), 26, Style.TEXT, true))
	for id: String in Catalog.CARS:
		var c: Dictionary = Catalog.CARS[id]
		var b := _card(v)
		var livery: String = _paint.get(id, c.livery[0])
		var top := HBoxContainer.new()
		var nm := Style.label("%s　%d" % [Catalog.car_name(id), c.year] + Settings.t("年款", "年式"), 22, Style.TEXT, true)
		nm.size_flags_horizontal = SIZE_EXPAND_FILL
		top.add_child(nm)
		top.add_child(Style.label(Style.yen(c.price), 24, Style.GOLD, true))
		b.add_child(top)
		_text(b, "%d PS　%s %.1f km/L　%s　%s ×%.2f" % [int(c.power / 735.5), "LPG" if c.fuel == "lpg" else Settings.t("汽油", "ガソリン"), 1.0 / c.use, "%d%s" % [c.seats, Settings.t("名乘客", "名")], Settings.t("舒适度", "快適性"), c.comfort])
		var h := HBoxContainer.new()
		for l: String in c.livery:
			var k := Button.new()
			var col: Color = CarModel.LIVERIES[l].get("paint2", CarModel.LIVERIES[l].paint)
			var sb := Style.box(col.linear_to_srgb(), 20, Style.GOLD if l == livery else Color(1, 1, 1, 0.3), 0, 3)
			for st in ["normal", "hover", "pressed"]:
				k.add_theme_stylebox_override(st, sb)
			k.custom_minimum_size = Vector2(40, 40)
			k.pressed.connect(func() -> void:
				_paint[id] = l
				_show.show_car(id, l, 5, 3)
				refresh())
			h.add_child(k)
		h.add_child(Style.button(Settings.t("查看", "見る"), func() -> void: _show.show_car(id, livery, 5, 3), 18))
		var buy := Style.button(Settings.t("购买", "購入"), func() -> void:
			if Game.p.cash < c.price:
				say(Settings.t("资金不足，可以去银行贷款", "資金が足りません。銀行で借入できます"))
				return
			Screen.ask(self, Settings.t("购买 %s？价格 %s", "%s を購入しますか？ %s") % [Catalog.car_name(id), Style.yen(c.price)], func() -> void:
				Game.buy_car(id, livery)
				Audio.play("coins", -8.0)
				refresh()), 18)
		buy.disabled = not Game.owner() or p.cars.size() >= 9
		h.add_child(buy)
		b.add_child(h)


func _business(v: VBoxContainer) -> void:
	var p := Game.p
	if not Game.owner():
		var b := _card(v)
		b.add_child(Style.label(Settings.t("开办个人出租车", "個人タクシー開業"), 26, Style.TEXT, true))
		_text(b, Settings.t("独立后车费全归自己，但燃料、保险、维修、平台手续费都由自己承担。", "独立すると運賃はすべて自分の収入。燃料・保険・整備・手数料も自己負担です。"))
		for q: Array in [[p.stats.trips >= Game.NEED_TRIPS, Settings.t("完成 %d 趟载客", "実車 %d 回") % Game.NEED_TRIPS + "  (%d)" % int(p.stats.trips)],
				[Game.rating() >= Game.NEED_RATING, Settings.t("评分 %.1f 以上", "評価 %.1f 以上") % Game.NEED_RATING + "  (%.2f)" % Game.rating()],
				[p.points < 3, Settings.t("违章扣分低于 3 分", "違反点数 3点未満") + "  (%d)" % int(p.points)],
				[p.cash >= Game.LICENCE_FEE, Settings.t("开业费用 %s", "開業費用 %s") % Style.yen(Game.LICENCE_FEE)]]:
			b.add_child(Style.label(("✓ " if q[0] else "・ ") + q[1], 20, Style.GREEN if q[0] else Style.DIM))
		var bt := Style.button(Settings.t("提交申请", "許可を申請する"), func() -> void:
			if Game.go_independent():
				say(Settings.t("恭喜开业！请在“车辆”里购买营业用车", "開業おめでとうございます！「車両」で営業車を購入してください"))
				refresh())
		bt.disabled = not Game.can_go_independent() or p.cash < Game.LICENCE_FEE
		b.add_child(bt)
		return
	v.add_child(Style.label(Settings.t("雇用的司机", "乗務員"), 26, Style.TEXT, true))
	if p.staff.is_empty():
		_text(v, Settings.t("还没有员工。雇用司机并分配车辆后，他们会在你休息和出车时赚钱。", "まだ乗務員がいません。採用して車両を割り当てると、毎日売上を上げてくれます。"))
	for s: Dictionary in p.staff:
		var b := _card(v)
		b.add_child(Style.label("%s　%s %d" % [s.name, Settings.t("技能", "技能"), int(s.skill * 100)], 22, Style.TEXT, true))
		_text(b, Settings.t("累计营业额 ", "累計営収 ") + Style.yen(s.sales) + "　" + (Settings.t("车辆：", "車両: ") + Catalog.car_name(p.cars[int(s.car)].id) if int(s.car) >= 0 else Settings.t("未分配车辆", "車両なし")))
		var h := HBoxContainer.new()
		if int(s.car) >= 0:
			h.add_child(Style.button(Settings.t("收回车辆", "車両を外す"), func() -> void:
				s.car = -1
				Game.save()
				refresh(), 18))
		else:
			for i in p.cars.size():
				var free: bool = i != p.car
				for q: Dictionary in p.staff:
					if int(q.car) == i:
						free = false
				if free:
					h.add_child(Style.button("+ " + Catalog.car_name(p.cars[i].id), func() -> void:
						s.car = i
						Game.save()
						refresh(), 18))
		h.add_child(Style.button(Settings.t("解雇", "解雇"), func() -> void:
			Screen.ask(self, Settings.t("解雇 %s？", "%s を解雇しますか？") % s.name, func() -> void:
				p.staff.erase(s)
				Game.save()
				refresh()), 18))
		b.add_child(h)
	v.add_child(Style.label(Settings.t("应聘者（每周更新）", "応募者（毎週更新）"), 24, Style.TEXT, true))
	for a: Dictionary in Game.applicants():
		var b := _card(v)
		var h := HBoxContainer.new()
		var l := Style.label("%s　%d%s　%s %d" % [a.name, a.age, Settings.t("岁", "歳"), Settings.t("技能", "技能"), int(a.skill * 100)], 20)
		l.size_flags_horizontal = SIZE_EXPAND_FILL
		h.add_child(l)
		h.add_child(Style.button(Settings.t("录用 ", "採用 ") + Style.yen(a.fee), func() -> void:
			if Game.hire(a):
				refresh()
			else:
				say(Settings.t("资金不足", "資金が足りません")), 18))
		b.add_child(h)


func _bank(v: VBoxContainer) -> void:
	var p := Game.p
	var b := _card(v)
	b.add_child(Style.label(Settings.t("贷款余额 ", "借入残高 ") + Style.yen(p.loan), 28, Style.TEXT, true))
	_text(b, Settings.t("额度 %s　年利率 2.8%%，按日计息", "限度額 %s　年利 2.8%%（日割り）") % Style.yen(Game.loan_limit()))
	for q: Array in [[Settings.t("借入", "借りる"), Game.borrow], [Settings.t("偿还", "返す"), Game.repay]]:
		b.add_child(Style.label(q[0], 20, Style.TEXT, true))
		var h := HBoxContainer.new()
		for n: int in [100000, 500000, 1000000, 5000000]:
			var bt := Style.button(Style.yen(n), func() -> void:
				q[1].call(n)
				refresh(), 18)
			bt.disabled = p.loan >= Game.loan_limit() if q[1] == Game.borrow else (p.loan <= 0 or p.cash <= 0)
			h.add_child(bt)
		b.add_child(h)


func _records(v: VBoxContainer) -> void:
	var s: Dictionary = Game.p.stats
	var b := _card(v)
	b.add_child(Style.label(Settings.t("累计成绩", "累計成績"), 26, Style.TEXT, true))
	var ratio: float = s.paid_km / maxf(s.km, 0.1) * 100.0
	for q: Array in [[Settings.t("载客趟数", "実車回数"), str(int(s.trips))], [Settings.t("总营业额", "総営収"), Style.yen(s.sales)], [Settings.t("行驶里程", "総走行距離"), "%.1f km" % s.km],
			[Settings.t("实车率", "実車率"), "%.0f%%" % ratio], [Settings.t("最高单笔车费", "最高運賃"), Style.yen(s.best_fare)], [Settings.t("最高日营业额", "最高日営収"), Style.yen(s.best_day)],
			[Settings.t("累计罚款", "反則金累計"), Style.yen(s.fines)], [Settings.t("当前扣分", "違反点数"), "%d / 6" % int(Game.p.points)], [Settings.t("出勤次数", "乗務回数"), str(int(s.shifts))]]:
		b.add_child(Hud._row(q[0], q[1], Style.TEXT, 19))
	var g := _card(v)
	g.add_child(Style.label(Settings.t("最近的乘务", "最近の乗務"), 22, Style.TEXT, true))
	var log_: Array = Game.p.log
	for i in range(log_.size() - 1, maxi(log_.size() - 9, -1), -1):
		var x: Dictionary = log_[i]
		var u := Time.get_datetime_dict_from_unix_time(Time.get_unix_time_from_datetime_dict(Game.START) + int(x.day) * 86400)
		g.add_child(Hud._row("%d/%d　%d%s　%.0f km" % [u.month, u.day, int(x.trips), Settings.t("趟", "回"), x.km], Style.yen(x.sales), Style.TEXT, 18))
	if log_.is_empty():
		_text(g, Settings.t("还没有记录", "記録はまだありません"))
