extends Node
## Tariff and career arithmetic.
var bad := 0

func eq(what: String, a: Variant, b: Variant) -> void:
	if a != b:
		bad += 1
		print("FAIL ", what, ": ", a, " expected ", b)


func run(_a: PackedStringArray) -> int:
	eq("tokyo 1.0 km", Meter.estimate("tokyo", 1000, 0, 12), 500)
	eq("tokyo 1.1 km", Meter.estimate("tokyo", 1100, 0, 12), 600)
	eq("tokyo 1.232 km", Meter.estimate("tokyo", 1232, 0, 12), 600)
	eq("tokyo 5 km", Meter.estimate("tokyo", 5000, 0, 12), 500 + 18 * 100)
	eq("tokyo 5 km night", Meter.estimate("tokyo", 5000, 0, 23), 500 + 22 * 100)
	eq("chiba 1.06 km", Meter.estimate("chiba", 1060, 0, 12), 500)
	eq("chiba 3 km", Meter.estimate("chiba", 3000, 0, 12), 500 + 9 * 100)
	eq("night 4:59", Meter.is_night(Meter.tariffs().tokyo, 4.98), true)
	eq("night 5:00", Meter.is_night(Meter.tariffs().tokyo, 5.0), false)
	eq("night 22:00", Meter.is_night(Meter.tariffs().tokyo, 22.0), true)
	eq("toll min", Meter.toll("tokyo", 2000), 300)
	eq("toll max", Meter.toll("tokyo", 90000), 1950)
	# driving 3 km at 36 km/h, then waiting 170 s
	var m := Meter.new("tokyo")
	m.set_state(Meter.State.HIRED)
	for i in 3000:
		m.run(1.0, 0.1, 36.0, 12.0, false)
	eq("meter 3 km", m.metered(), 500 + 9 * 100)
	for i in 170:
		m.run(0.0, 1.0, 0.0, 12.0, false)
	eq("meter + wait", m.metered(), 500 + 11 * 100)
	for i in 100:
		m.run(0.0, 1.0, 0.0, 12.0, true)
	eq("no waiting charge on expressway", m.metered(), 500 + 11 * 100)
	Game.file = "user://career_test.json"
	# career
	var keep: Dictionary = Game.p
	Game.p = Game.fresh("test", "tokyo")
	eq("weekday", Game.date().weekday, 1)
	Game.begin_shift()
	for i in 30:
		Game.add_trip(2200, 4.0, 4.5)
	eq("sales", Game.today.sales, 66000)
	eq("independent ok", Game.can_go_independent(), true)
	eq("independent no money", Game.go_independent(), false)
	var cash: int = Game.p.cash
	Game.p.erase("noop")
	var r := {}
	r = Game.end_shift(12.0)
	eq("wage", r.wage, 33000)
	eq("cash", Game.p.cash, cash + 33000)
	eq("day off", Game.p.day, 2)
	Game.p.cash = 6000000
	eq("independent", Game.go_independent(), true)
	eq("buy", Game.buy_car("comfort", "green"), true)
	eq("car", Game.car().id, "comfort")
	Game.buy_car("jpntaxi", "black")
	eq("hire", Game.hire(Game.applicants()[0]), true)
	Game.p.staff[0].car = 1
	var c1: int = Game.p.cash
	Game.begin_shift()
	r = Game.end_shift(10)
	eq("staff earned", r.staff.size(), 1)
	print("staff net ", r.staff_pay, "  cash change ", Game.p.cash - c1)
	Game.fine(9000, 6)
	Game.begin_shift()
	r = Game.end_shift(10)
	eq("suspended", r.suspended, 30)
	eq("points reset", Game.p.points, 0)
	Game.p = keep
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.file))
	print("career_test: ", "ok" if bad == 0 else "%d failed" % bad)
	return bad
