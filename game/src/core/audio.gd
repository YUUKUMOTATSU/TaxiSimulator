extends Node
## Sound effects, the engine mix and ambience.

const DIR := "res://assets/audio/"
const LOOPS := ["engine_low", "engine_high", "motor", "road", "wet_road", "wind", "skid", "rain", "city", "horn"]
var _s := {}
var _pool: Array[AudioStreamPlayer] = []
var _pool3: Array[AudioStreamPlayer3D] = []
var _loop := {}
var car: PlayerCar
var inside := true
var _blink := false
var _horn := false


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	for f in ResourceLoader.list_directory(DIR):
		if f.ends_with(".wav"):
			var n := f.get_basename()
			var w: AudioStreamWAV = load(DIR + f)
			if n in LOOPS:
				w = w.duplicate()
				w.loop_mode = AudioStreamWAV.LOOP_FORWARD
				w.loop_begin = 0
				w.loop_end = int(w.get_length() * w.mix_rate)
			_s[n] = w
	for _i in 10:
		var a := AudioStreamPlayer.new()
		add_child(a)
		_pool.append(a)
	for _i in 6:
		var a := AudioStreamPlayer3D.new()
		a.unit_size = 14.0
		a.max_distance = 220.0
		add_child(a)
		_pool3.append(a)
	for n: String in LOOPS:
		var a := AudioStreamPlayer.new()
		a.stream = _s[n]
		a.volume_db = -80.0
		add_child(a)
		_loop[n] = a


func play(n: String, db := 0.0, pitch := 1.0) -> void:
	for a in _pool:
		if not a.playing:
			a.stream = _s[n]
			a.volume_db = db + linear_to_db(maxf(Settings.vol.ui, 0.001))
			a.pitch_scale = pitch
			a.play()
			return


func play_at(n: String, p: Vector3, db := 0.0) -> void:
	for a in _pool3:
		if not a.playing:
			a.stream = _s[n]
			a.position = p
			a.volume_db = db + linear_to_db(maxf(Settings.vol.world, 0.001))
			a.play()
			if n in LOOPS:
				get_tree().create_timer(0.5).timeout.connect(a.stop)
			return


func attach(c: PlayerCar) -> void:
	car = c
	for n: String in LOOPS:
		if c:
			_loop[n].play(randf())
		else:
			_loop[n].stop()


func _mix(n: String, vol: float, pitch := 1.0, k := "engine") -> void:
	var a: AudioStreamPlayer = _loop[n]
	var v: float = clampf(vol, 0.0, 1.0) * Settings.vol[k]
	a.volume_db = lerpf(a.volume_db, linear_to_db(maxf(v, 0.0001)), 0.25)
	a.pitch_scale = clampf(pitch, 0.2, 3.0)


func _process(_dt: float) -> void:
	if car == null or not is_instance_valid(car):
		car = null
		return
	var quiet := get_tree().paused
	var v := absf(car.speed)
	var cab := 0.55 if inside else 1.0
	if quiet:
		cab = 0.0
	var r := car.rpm
	var hi := smoothstep(1700.0, 3600.0, r)
	var pull := 0.35 + 0.65 * car.throttle
	var on := clampf(r / 600.0, 0.0, 1.0)
	_mix("engine_low", 0.30 * (1.0 - hi) * on * pull * cab, r / 30.0 / 50.0 * 1.0)
	_mix("engine_high", 0.26 * hi * on * pull * cab, r / 30.0 / 100.0)
	var ev := 1.0 if car.data.gears == 0 else 0.0
	_mix("motor", 0.05 * ev * clampf(v / 4.0, 0, 1) * (0.3 + absf(car.accel.y) * 3.0) * cab, 0.35 + v * 0.055)
	_mix("road", clampf(v / 26.0, 0.0, 1.0) * 0.42 * cab, 0.7 + v * 0.018, "world")
	var wet := 0.0
	var rain := 0.0
	var city := get_tree().get_first_node_in_group("city_env")
	if city:
		wet = city.wet
		rain = city.rain_now
	_mix("wet_road", wet * clampf(v / 18.0, 0, 1) * 0.35 * cab, 0.9 + v * 0.01, "world")
	_mix("rain", rain * (0.5 if inside else 0.3) * (0.0 if quiet else 1.0), 1.0, "world")
	_mix("wind", clampf((v - 12.0) / 22.0, 0, 1) * 0.35 * (0.6 if inside else 1.0) * (0.0 if quiet else 1.0), 0.8 + v * 0.015, "world")
	_mix("skid", smoothstep(0.35, 0.9, car.slip) * 0.5 * cab, 0.9 + car.slip * 0.2, "world")
	_mix("city", 0.16 * (0.5 if inside else 1.0) * (0.0 if quiet else 1.0), 1.0, "world")
	_mix("horn", 0.7 if not quiet and Input.is_action_pressed("horn") and Controls.driving else 0.0, 1.0, "world")
	if car.blink_on != _blink:
		_blink = car.blink_on
		if car.blinker != 0 or not _blink:
			play("tick" if _blink else "tock", -12.0)
