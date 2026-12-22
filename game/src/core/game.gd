extends Node
## The player's career: money, cars, staff, licence and calendar. Everything that is saved.

signal money_changed(delta: int, why: String)
signal saved

var file := "user://career.json"
const START := {"year": 2026, "month": 11, "day": 2, "hour": 0, "minute": 0, "second": 0}
const SHARE := 0.55             # commission of a company driver
const TAX := 1.1                # fares include 10 % consumption tax
const RANKS := [[0, {"zh": "实习司机", "ja": "新人乗務員"}], [12, {"zh": "正式司机", "ja": "一般乗務員"}], [40, {"zh": "资深司机", "ja": "ベテラン乗務員"}],
	[100, {"zh": "优良司机", "ja": "優良運転者"}], [220, {"zh": "大师司机", "ja": "マスター"}]]
## one-time cost of going independent
const LICENCE_FEE := 350000
const NEED_TRIPS := 25
const NEED_RATING := 4.0
const GARAGE_COST := 1800000    # office and parking for a second region or for staff

var p := {}                     # profile
var today := {}                 # running totals of the shift


static func fresh(driver: String, region: String) -> Dictionary:
	return {"v": 1, "name": driver, "region": region, "day": 0, "hour": 7.0, "cash": 80000, "status": "employee",
		"xp": 0, "ratings": [], "points": 0, "clean": 0, "loan": 0, "cars": [], "car": -1,
		"lent": {"id": "jpntaxi", "livery": "indigo", "plate": 3, "fuel": 1.0, "damage": 0.0, "dirt": 0.1, "odo": 86200.0},
		"offices": [region], "staff": [], "weather_seed": randi() % 100000,
		"stats": {"trips": 0, "sales": 0, "km": 0.0, "paid_km": 0.0, "shifts": 0, "fines": 0, "best_fare": 0, "best_day": 0, "earned": 0},
		"log": [], "tutorial": 0}


func exists() -> bool:
	return FileAccess.file_exists(file)


func start_new(driver: String, region: String) -> void:
	p = fresh(driver, region)
	save()


func load_game() -> bool:
	if not exists():
		return false
	var d: Variant = JSON.parse_string(FileAccess.get_file_as_string(file))
	if not d is Dictionary or not d.has("cash"):
		return false
	p = fresh("", "tokyo")
	for k: String in d:
		p[k] = d[k]
	for k in ["day", "cash", "xp", "points", "clean", "loan", "car"]:
		p[k] = int(p[k])
	return true


func save() -> void:
	if p.is_empty():
		return
	var tmp := file + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return
	f.store_string(JSON.stringify(p, "\t"))
	f.close()
	DirAccess.rename_absolute(ProjectSettings.globalize_path(tmp), ProjectSettings.globalize_path(file))
	saved.emit()


# ---------------------------------------------------------------- calendar
func date() -> Dictionary:
	return Time.get_datetime_dict_from_unix_time(Time.get_unix_time_from_datetime_dict(START) + int(p.day) * 86400)


func date_text() -> String:
	var d := date()
	return "%d/%d（%s）" % [d.month, d.day, "日月火水木金土"[d.weekday] if Settings.lang == "ja" else "日一二三四五六"[d.weekday]]


func day_of_year() -> int:
	var d := date()
	var a := Time.get_unix_time_from_datetime_dict({"year": d.year, "month": 1, "day": 1, "hour": 0, "minute": 0, "second": 0})
	return int((Time.get_unix_time_from_datetime_dict(START) + int(p.day) * 86400 - a) / 86400) + 1


func weekend() -> bool:
	return date().weekday in [0, 6]


func advance(hours: float) -> void:
	p.hour += hours
	while p.hour >= 24.0:
		p.hour -= 24.0
		_next_day()


## {cloud, rain} for an hour of a day; continuous and the same after reloading.
func weather(day: int, hour: float) -> Vector2:
	var t := day * 24.0 + hour
	var a := t / 9.0
	var i := floori(a)
	var w := smoothstep(0.0, 1.0, a - i)
	var x := lerpf(_rnd(i), _rnd(i + 1), w)
	var month: int = date().month
	var wet: float = [0.12, 0.16, 0.24, 0.26, 0.28, 0.42, 0.34, 0.28, 0.38, 0.32, 0.20, 0.12][month - 1]
	var rain := smoothstep(1.0 - wet, 1.0 - wet * 0.35, x)
	return Vector2(clampf(x * 1.1, 0.08, 1.0), rain if rain > 0.08 else 0.0)


func _rnd(i: int) -> float:
	return float(absi(hash(i * 92821 + int(p.weather_seed))) % 10000) / 10000.0


# ------------------------------------------------------------------- money
func pay(yen: int, why := "") -> void:
	p.cash += yen
	if yen > 0:
		p.stats.earned += yen
	money_changed.emit(yen, why)


func rating() -> float:
	if p.ratings.is_empty():
		return 4.2
	var s := 0.0
	for r: float in p.ratings:
		s += r
	return s / p.ratings.size()


func rank() -> int:
	var r := 0
	for i in RANKS.size():
		if p.xp >= RANKS[i][0]:
			r = i
	return r


func rank_name() -> String:
	return Settings.pick(RANKS[rank()][1])


func owner() -> bool:
	return p.status == "owner"


func car() -> Dictionary:
	return p.cars[p.car] if owner() and p.car >= 0 and p.car < p.cars.size() else p.lent


func add_trip(yen: int, km: float, stars: float) -> void:
	p.stats.trips += 1
	p.stats.sales += yen
	p.stats.paid_km += km
	p.stats.best_fare = maxi(int(p.stats.best_fare), yen)
	p.xp += 1 if stars >= 3.0 else 0
	p.ratings.append(stars)
	if p.ratings.size() > 40:
		p.ratings.pop_front()
	if today:
		today.trips += 1
		today.sales += yen
		today.paid_km += km


func fine(yen: int, pts: int) -> void:
	pay(-yen, Settings.t("罚款", "反則金"))
	p.points += pts
	p.clean = 0
	p.stats.fines += yen
	if today:
		today.fines += yen


# ------------------------------------------------------------------- shifts
func begin_shift() -> void:
	today = {"trips": 0, "sales": 0, "km": 0.0, "paid_km": 0.0, "fines": 0, "fuel": 0, "tolls": 0, "tips": 0, "start_day": p.day, "start": p.hour,
		"quest": [3, 6, 10], "quest_yen": [500, 1200, 2500]}


## Pays wages, runs the calendar to the next duty and returns the daily report.
func end_shift(hours: float) -> Dictionary:
	var r := today.duplicate(true)
	r.hours = hours
	r.wage = 0
	r.fuel_cost = 0
	r.insurance = 0
	if owner():
		r.insurance = 1400          # taxi insurance and association fee per duty
		pay(-r.insurance, Settings.t("保险与组合费", "保険・組合費"))
	else:
		r.wage = int(r.sales / TAX * SHARE / 10.0) * 10
		pay(r.wage, Settings.t("提成工资", "歩合給"))
	p.stats.shifts += 1
	p.stats.km += r.km
	p.stats.best_day = maxi(int(p.stats.best_day), int(r.sales))
	p.log.append({"day": p.day, "sales": r.sales, "trips": r.trips, "km": snappedf(r.km, 0.1), "net": r.wage if not owner() else r.sales - r.fuel - r.fines - r.insurance})
	if p.log.size() > 60:
		p.log.pop_front()
	if r.fines == 0:
		p.clean += 1
		if p.clean >= 5 and p.points > 0:
			p.points = 0
			r.cleared = true
	r.staff = []
	r.staff_pay = 0
	r.interest = 0
	# alternate-day duty: the next one starts on the morning after the day off
	var next: int = maxi(p.day, int(r.start_day)) + 2
	while p.day < next:
		_next_day(r)
	p.hour = 7.0
	r.suspended = 0
	if p.points >= 6:
		r.suspended = 30 if p.points < 9 else 60
		r.course = 11700 if r.suspended == 30 else 19500      # short training course
		pay(-r.course, Settings.t("违章者讲习", "違反者講習"))
		for _i in r.suspended:
			_next_day(r)
		p.points = 0
	today = {}
	save()
	return r


func _next_day(r := {}) -> void:
	p.day += 1
	var inc := 0
	for s: Dictionary in p.staff:
		if int(s.car) < 0 or int(s.car) >= p.cars.size() or int(s.car) == p.car:
			continue
		var c: Dictionary = p.cars[int(s.car)]
		if c.damage > 0.6 or p.day % 2 == int(s.shift):
			continue
		# a duty by an employed driver: sales, less wages, fuel and wear
		var sales := int(randf_range(38000, 62000) * lerpf(0.75, 1.25, s.skill) * (1.1 if c.id in ["crown", "alphard"] else 1.0) / 10.0) * 10
		var km := randf_range(190, 270)
		var fuel_yen := int(km * Catalog.CARS[c.id].use * Catalog.FUEL_PRICE[Catalog.CARS[c.id].fuel])
		var net := int(sales / TAX * (1.0 - SHARE)) - fuel_yen - 1400
		s.sales += sales
		s.skill = minf(s.skill + 0.004, 1.0)
		c.odo += km
		c.damage = minf(c.damage + randf() * 0.012 * (1.4 - s.skill), 1.0)
		c.dirt = minf(c.dirt + 0.1, 1.0)
		inc += net
		if r.has("staff"):
			r.staff.append([s.name, sales, net])
	if inc:
		pay(inc, Settings.t("员工营业收入", "乗務員の営業収入"))
		if r.has("staff_pay"):
			r.staff_pay += inc
	if p.loan > 0:
		var i := maxi(1, int(p.loan * 0.028 / 365.0))
		pay(-i, Settings.t("贷款利息", "利息"))
		if r.has("interest"):
			r.interest += i


# ------------------------------------------------------------------ business
func can_go_independent() -> bool:
	return not owner() and p.stats.trips >= NEED_TRIPS and rating() >= NEED_RATING and p.points < 3


func go_independent() -> bool:
	if not can_go_independent() or p.cash < LICENCE_FEE:
		return false
	pay(-LICENCE_FEE, Settings.t("个人出租车营业许可", "個人タクシー事業許可"))
	p.status = "owner"
	p.car = -1
	save()
	return true


func buy_car(id: String, livery: String) -> bool:
	var c: Dictionary = Catalog.CARS[id]
	if p.cash < c.price:
		return false
	pay(-int(c.price), Catalog.car_name(id))
	p.cars.append({"id": id, "livery": livery, "plate": randi() % 16, "fuel": 1.0, "damage": 0.0 if id != "comfort" else 0.06, "dirt": 0.05,
		"odo": 40.0 if id != "comfort" else 312000.0})
	if p.car < 0:
		p.car = p.cars.size() - 1
	save()
	return true


func resale(c: Dictionary) -> int:
	return int(Catalog.CARS[c.id].price * 0.72 * (1.0 - 0.5 * c.damage) * clampf(1.0 - c.odo / 700000.0, 0.25, 1.0) / 1000.0) * 1000


func sell_car(i: int) -> void:
	pay(resale(p.cars[i]), Settings.t("卖车", "車両売却"))
	p.cars.remove_at(i)
	if p.car == i:
		p.car = 0 if p.cars.size() else -1
	elif p.car > i:
		p.car -= 1
	for s: Dictionary in p.staff:
		if int(s.car) == i:
			s.car = -1
		elif int(s.car) > i:
			s.car -= 1
	save()


func repair_cost(c: Dictionary) -> int:
	return int(c.damage * Catalog.CARS[c.id].price * 0.22 / 100.0) * 100


func service(c: Dictionary) -> void:
	if owner():
		pay(-repair_cost(c), Settings.t("修理保养", "修理・整備"))
	c.damage = 0.0
	save()


func wash(c: Dictionary) -> void:
	if owner():
		pay(-800, Settings.t("洗车", "洗車"))
	c.dirt = 0.0
	save()


func loan_limit() -> int:
	return 500000 + rank() * 1500000 + (3000000 if owner() else 0)


func borrow(yen: int) -> void:
	yen = mini(yen, loan_limit() - int(p.loan))
	if yen > 0:
		p.loan += yen
		pay(yen, Settings.t("银行贷款", "借入"))
		save()


func repay(yen: int) -> void:
	yen = mini(yen, mini(int(p.loan), int(p.cash)))
	if yen > 0:
		p.loan -= yen
		pay(-yen, Settings.t("偿还贷款", "返済"))
		save()


## Applicants change every week.
func applicants() -> Array:
	var rng := RandomNumberGenerator.new()
	rng.seed = int(p.weather_seed) + int(p.day) / 7
	var out := []
	var fam := ["佐藤", "鈴木", "高橋", "田中", "伊藤", "渡辺", "山本", "中村", "小林", "加藤", "吉田", "山田", "佐々木", "松本", "井上", "木村", "清水", "林", "斎藤", "阿部"]
	var giv := ["健一", "誠", "浩", "美咲", "大輔", "翔太", "由美", "和也", "恵子", "隆", "直樹", "舞", "修", "久美子", "剛", "拓也"]
	for _i in 4:
		var sk := snappedf(rng.randf_range(0.15, 0.85), 0.01)
		out.append({"name": fam[rng.randi() % fam.size()] + " " + giv[rng.randi() % giv.size()], "skill": sk, "fee": int(60000 + sk * 240000) / 1000 * 1000, "age": rng.randi_range(24, 66)})
	for s: Dictionary in p.staff:
		out = out.filter(func(a: Dictionary) -> bool: return a.name != s.name)
	return out


func hire(a: Dictionary) -> bool:
	if p.cash < a.fee or p.staff.size() >= 8:
		return false
	pay(-int(a.fee), Settings.t("录用费用", "採用費"))
	p.staff.append({"name": a.name, "skill": a.skill, "car": -1, "shift": p.staff.size() % 2, "sales": 0})
	save()
	return true
