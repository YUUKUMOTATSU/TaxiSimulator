class_name Meter
extends RefCounted
## Taximeter with the combined time and distance tariff.

enum State {VACANT, HIRED, PICKUP, OFF, PAY, RESERVED}   # 空車 賃走 迎車 回送 支払 予約
const LABEL := ["空車", "賃走", "迎車", "回送", "支払", "予約"]
static var _data := {}

var tariff := {}
var state := State.OFF
var acc := 0.0                  # metered distance, waiting time converted to metres
var dist := 0.0
var slow := 0.0                 # seconds below the threshold speed
var extras := {}                # name -> yen
var night := false
var clicks := 0
signal ticked(fare: int)
signal changed(state: int)


static func tariffs() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string("res://data/fares.json"))
	return _data


func _init(region: String) -> void:
	tariff = tariffs()[region]


static func is_night(t: Dictionary, hour: float) -> bool:
	var h := fposmod(hour, 24.0)
	return h >= t.night_from or h < t.night_to


func set_state(s: int) -> void:
	if s == state:
		return
	if s == State.HIRED and state != State.PAY:
		acc = 0.0
		dist = 0.0
		slow = 0.0
		clicks = 0
	state = s as State
	changed.emit(s)


## metres and seconds since the last call. Waiting time is not charged on expressways.
func run(ds: float, dt: float, kmh: float, hour: float, expressway: bool) -> void:
	if state != State.HIRED:
		return
	night = is_night(tariff, hour)
	var k: float = tariff.night_rate if night else 1.0
	dist += ds
	if kmh <= tariff.slow_kmh and not expressway:
		slow += dt
		acc += dt / tariff.slow_s * tariff.add_m * k
	else:
		acc += ds * k
	var c := _clicks(tariff, acc)
	if c > clicks:
		clicks = c
		ticked.emit(metered())


static func _clicks(t: Dictionary, a: float) -> int:
	return maxi(0, int(ceil((a - t.base_m) / t.add_m)))


func metered() -> int:
	return int(tariff.base_yen) + clicks * int(tariff.add_yen)


func extra() -> int:
	var n := 0
	for k: String in extras:
		n += int(extras[k])
	return n


func total() -> int:
	return metered() + extra()


## Fraction of the way to the next click.
func to_next() -> float:
	var t: float = acc - tariff.base_m
	return acc / tariff.base_m if t < 0.0 else fposmod(t, tariff.add_m) / tariff.add_m


## Expected fare of a trip; slow_s is the time spent crawling or standing.
static func estimate(region: String, metres: float, slow_s: float, hour: float) -> int:
	var t: Dictionary = tariffs()[region]
	var k: float = t.night_rate if is_night(t, hour) else 1.0
	return int(t.base_yen) + _clicks(t, (metres + slow_s / t.slow_s * t.add_m) * k) * int(t.add_yen)


static func toll(region: String, metres: float) -> int:
	var t: Dictionary = tariffs()[region].toll
	var y: float = (t.per_km * metres / 1000.0 + t.terminal) * 1.1
	return int(clampf(roundf(y / 10.0) * 10.0, t.min, t.max))
