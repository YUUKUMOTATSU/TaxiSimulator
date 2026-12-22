class_name Ride
extends RefCounted
## One passenger: where they want to go, what they are like and how they felt.

const TYPES := {
	"office": {"kinds": ["suit_m", "suit_f", "coat_m"], "zh": "上班族", "ja": "会社員", "sense": 1.0, "patience": 1.0},
	"shopper": {"kinds": ["skirt_f", "coat_f", "casual_m"], "zh": "购物客", "ja": "買い物客", "sense": 1.0, "patience": 1.1},
	"elder": {"kinds": ["coat_f", "coat_m", "casual_m"], "zh": "老人", "ja": "ご高齢の方", "sense": 1.6, "patience": 1.4},
	"tourist": {"kinds": ["travel_f", "cap_m", "casual_m"], "zh": "游客", "ja": "観光客", "sense": 0.9, "patience": 1.3},
	"drunk": {"kinds": ["suit_m", "casual_m", "coat_m"], "zh": "醉酒乘客", "ja": "酔客", "sense": 1.9, "patience": 0.8},
	"hurry": {"kinds": ["suit_m", "suit_f"], "zh": "赶时间的乘客", "ja": "お急ぎの方", "sense": 0.7, "patience": 0.6},
}
const NAMES := ["佐藤", "鈴木", "高橋", "田中", "伊藤", "渡辺", "山本", "中村", "小林", "加藤", "吉田", "山田", "松本", "井上", "木村", "林", "清水", "山崎", "森", "池田"]
const PAY := {"cash": {"zh": "现金", "ja": "現金"}, "card": {"zh": "信用卡", "ja": "クレジットカード"}, "ic": {"zh": "交通 IC 卡", "ja": "交通系IC"}, "qr": {"zh": "扫码支付", "ja": "QR決済"},
	"app": {"zh": "App 支付", "ja": "アプリ決済"}}

static var scale := 1.0         # shortens trips in tests
var source := "street"          # street, app, radio, stand
var type := "office"
var name := ""
var pay := "cash"
var seats := 1
var mates: Array[Figure] = []       # people travelling with the passenger
var dest := {}
var dest_way := -1
var dest_s := 0.0
var dest_name := ""
var from := {}
var from_way := -1
var from_s := 0.0
var from_name := ""
var estimate := 0
var direct := 0.0               # rough street distance
var pickup_m := 0.0
var due := 0.0                  # seconds until the passenger gets impatient
var look := Vector4(-1, 0, 0, 0)
var figure := ""

var discomfort := 0.0
var notes := {}                 # reason -> stars lost (or won)
var time := 0.0
var planned := 0.0              # length of the first route after boarding
var driven := 0.0
var fare := 0
var tip := 0
var stars := 5.0


## Weights of destination kinds by hour.
static func taste(k: String, h: float, drunk: bool) -> float:
	var work := 1.0 if h >= 7.0 and h < 19.0 else 0.15
	var eve := 1.0 if h >= 17.0 or h < 4.0 else 0.2
	match k:
		"station": return 2.6 if h < 24.0 and h >= 5.0 else 0.4
		"office": return 2.4 * work
		"hospital": return 1.6 if h >= 7.0 and h < 17.0 else 0.15
		"school": return 0.8 * work
		"shop", "sight", "event": return 1.3 if h >= 9.0 and h < 20.0 else 0.1
		"food": return 1.0 if h >= 11.0 and h < 22.0 else 0.2
		"night": return 1.8 * eve
		"hotel": return 1.5
		"home": return (5.0 if drunk or h >= 21.0 or h < 4.0 else 1.6)
	return 0.0


static func create(city: City, at: Vector3, src: String, hour: float) -> Ride:
	var r := Ride.new()
	r.source = src
	var roll := randf()
	var late := hour >= 21.0 or hour < 4.0
	if late and roll < 0.38:
		r.type = "drunk"
	elif roll < 0.12:
		r.type = "hurry"
	elif hour >= 8.0 and hour < 18.0 and roll < 0.32:
		r.type = "elder"
	elif hour >= 9.0 and hour < 22.0 and roll < 0.46:
		r.type = "tourist"
	elif hour >= 10.0 and hour < 21.0 and roll < 0.68:
		r.type = "shopper"
	var kinds: Array = TYPES[r.type].kinds
	r.figure = kinds[randi() % kinds.size()]
	r.name = NAMES[randi() % NAMES.size()]
	r.seats = [1, 1, 1, 2, 2, 3][randi() % 6]
	r.pay = "app" if src == "app" else ["cash", "cash", "card", "card", "ic", "ic", "qr"][randi() % 7]
	# trip length: many short hops, a long tail, longer at night and from stands
	var median := 2700.0 * (1.75 if late else 1.0) * (1.25 if src in ["stand", "radio"] else 1.0)
	var want := clampf(median * scale * exp(randfn(0.0, 0.55)), 1100.0 * scale, 14000.0)
	var best := 1e9
	var list: Array = city.meta.dest
	for _i in 60:
		var d: Dictionary = list[randi() % list.size()]
		var w := taste(d.k, hour, r.type == "drunk")
		if w <= 0.0 or city.graph.cls(int(d.e)) == RoadGraph.MOTORWAY or city.graph.deck(int(d.e)):
			continue
		var m := city.graph.point(int(d.e), float(d.s)).distance_to(at) * 1.32
		if m < 900.0 * scale:
			continue
		var score := absf(log(m / want)) + randf() * 0.5 / w
		if score < best:
			best = score
			r.dest = d
			r.direct = m
	r.dest_way = Locator.way_of(r.dest)
	r.dest_s = Locator.s_of(city.graph, r.dest)
	r.dest_name = r.dest.n
	r.estimate = Meter.estimate(city.region, r.direct, r.direct / 1000.0 * 45.0, hour)
	return r


func type_name() -> String:
	return Settings.pick(TYPES[type])


func greet_key() -> String:
	if source in ["app", "radio"]:
		return "greet_app"
	return {"hurry": "greet_hurry", "drunk": "greet_drunk", "elder": "greet_old", "tourist": "greet_tourist"}.get(type, "greet")


func note(k: String, v: float) -> void:
	notes[k] = notes.get(k, 0.0) + v


## Ride comfort from the accelerations the passenger feels. Returns true when it hurt.
func feel(a: Vector2, jerk: float, dt: float, comfort: float) -> bool:
	var sense: float = TYPES[type].sense / comfort
	var x := maxf(absf(a.x) - 0.26, 0.0) * 1.1 + maxf(-a.y - 0.27, 0.0) * 1.4 + maxf(a.y - 0.24, 0.0) * 1.1 + maxf(jerk - 1.6, 0.0) * 0.05
	if x <= 0.0:
		discomfort = maxf(discomfort - dt * 0.004, 0.0)
		return false
	var was := int(discomfort * 1.6)
	discomfort += x * dt * 1.5 * sense
	return int(discomfort * 1.6) > was


func settle(comfort: float, dirt: float, late_s: float) -> void:
	var s := 5.0 - minf(discomfort * 0.8, 2.4)
	if discomfort < 0.25:
		note("smooth", 0.2)
	if planned > 500.0:
		var over := driven / planned
		if over > 1.25:
			note("detour", -clampf((over - 1.25) * 2.5, 0.2, 1.5))
	if dirt > 0.6:
		note("dirty", -0.3)
	if late_s > 0.0:
		note("late", -clampf(late_s / 120.0, 0.1, 1.2))
	if comfort > 1.05:
		note("car", 0.2)
	if type == "hurry":
		note("time", 0.3 if time < planned / 6.0 + 30.0 else -0.4)
	for k: String in notes:
		s += notes[k]
	if discomfort > 0.4:
		notes["rough"] = -minf(discomfort * 0.8, 2.4)
	stars = snappedf(clampf(s, 1.0, 5.0), 0.1)
