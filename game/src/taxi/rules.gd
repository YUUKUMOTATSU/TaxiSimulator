class_name Rules
extends RefCounted
## Watches how the player drives and reports breaches of traffic law.

signal violated(kind: String, caught: bool)
signal warned(zh: String, ja: String)

static var _data := {}
var g: RoadGraph
var car: PlayerCar
var loc: Locator
var people: People
var night := 0.0
var count := 0                  # breaches since the passenger got in
var _cool := {}
var _over := 0.0
var _over_max := 0.0
var _wrong := 0.0
var _dark := 0.0
var _slowest := 99.0
var _line_way := -1
var _line_d := 99.0


static func table() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string("res://data/rules.json"))
	return _data


func _init(graph: RoadGraph, c: PlayerCar, l: Locator, p: People) -> void:
	g = graph
	car = c
	loc = l
	people = p


func report(kind: String, hold := 25.0) -> void:
	if _cool.get(kind, 0.0) > 0.0:
		return
	_cool[kind] = hold
	count += 1
	violated.emit(kind, randf() < table()[kind].caught)


func step(dt: float) -> void:
	for k: String in _cool.keys():
		_cool[k] -= dt
	if loc.way < 0:
		return
	var kmh := absf(car.speed) * 3.6
	_line(kmh)
	_speed(kmh, dt)
	_side(kmh, dt)
	if night > 0.55 and car.head == 0 and kmh > 12.0:
		_dark += dt
		if _dark > 4.0 and _dark - dt <= 4.0:
			warned.emit("天黑了，请打开大灯", "ライトを点灯してください")
		if _dark > 25.0:
			_dark = 5.0
			report("no_light", 60.0)
	else:
		_dark = 0.0
	if car.door_open and kmh > 6.0:
		report("door", 20.0)
	if kmh > 12.0 and people and people.ahead_on_crossing(car.global_position, car.forward(), 4.0 + car.spec.length * 0.5):
		report("crossing", 20.0)


## Stop lines: red lights and stop signs.
func _line(kmh: float) -> void:
	var w := loc.way
	var ctl := g.control(w)
	if ctl == 0 or loc.align < 0.5 or g.internal(loc.e):
		if loc.changed and _line_way >= 0 and _line_d > 0.0 and _line_d < 6.0:
			_crossed(kmh)
		_line_way = -1
		return
	var nose: float = loc.s + car.spec.front
	var d := g.stop_line(w) - nose
	if w != _line_way:
		if _line_way >= 0 and _line_d > 0.0 and _line_d < 6.0 and loc.changed:
			_crossed(kmh)
		_line_way = w
		_slowest = 99.0
		_line_d = d
		return
	if d < 9.0 and d > -1.0:
		_slowest = minf(_slowest, kmh)
	if _line_d > 0.0 and d <= 0.0 and car.speed > 0.4:
		_crossed(kmh)
	_line_d = d


func _crossed(kmh: float) -> void:
	var w := _line_way
	_line_d = -1.0
	var ctl := g.control(w)
	var j := g.exit_junction(w)
	if ctl == 1 and j >= 0:
		var st := Signals.state(j, g.group(w))
		if st == Signals.RED or st == Signals.ARROW and car.blinker != 1 and car.wheel_angle > -0.1:
			report("signal", 6.0)
	elif ctl == 2 and _slowest > 3.0 and kmh > 5.0:
		report("stop", 6.0)


func _speed(kmh: float, dt: float) -> void:
	var over := kmh - loc.limit
	if over > 6.0:
		_over += dt
		_over_max = maxf(_over_max, over)
		if _over > 3.5:
			_over = 0.0
			var hw := loc.expressway()
			var k := "speed_15"
			if hw and _over_max >= 40.0 or not hw and _over_max >= 30.0:
				k = "speed_red"
			elif hw and _over_max >= 35.0:
				k = "speed_h40"
			elif hw and _over_max >= 30.0:
				k = "speed_h35"
			elif _over_max >= 25.0:
				k = "speed_30"
			elif _over_max >= 20.0:
				k = "speed_25"
			elif _over_max >= 15.0:
				k = "speed_20"
			_over_max = 0.0
			if k == "speed_15" and randf() < 0.6:
				warned.emit("已超速，限速 %d km/h" % int(loc.limit), "速度超過です。制限速度 %d km/h" % int(loc.limit))
				return
			report(k, 30.0)
	else:
		_over = maxf(_over - dt * 2.0, 0.0)
		_over_max = 0.0 if _over == 0.0 else _over_max


func _side(kmh: float, dt: float) -> void:
	if kmh < 14.0 or not loc.on_road or g.internal(loc.e) or absf(loc.align) < 0.8 or loc.s < g.trim_start(loc.way) + 6.0:
		_wrong = maxf(_wrong - dt, 0.0)
		return
	var bad := g.oneway(loc.e) and loc.way & 1 == 1
	if not g.oneway(loc.e) and g.width(loc.e) >= 5.6 and loc.off < -0.9:
		bad = true
	_wrong = _wrong + dt if bad else maxf(_wrong - dt * 2.0, 0.0)
	if _wrong > 1.5 and _wrong - dt <= 1.5:
		warned.emit("逆行！请靠左行驶", "逆走です！左側を走行してください")
	if _wrong > 4.5:
		_wrong = 0.0
		report("wrong_way", 20.0)
