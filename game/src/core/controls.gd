extends Node
## Keyboard, mouse and DualSense. Godot reports the pad through SDL, so the same
## bindings work over USB and Bluetooth.

signal device_changed(pad: bool)

## action: [keys, pad buttons, [axis, direction], zh, ja]
const MAP := {
	"throttle": [[KEY_W, KEY_UP], [], [JOY_AXIS_TRIGGER_RIGHT, 1], "油门", "アクセル"],
	"brake": [[KEY_S, KEY_DOWN], [], [JOY_AXIS_TRIGGER_LEFT, 1], "刹车", "ブレーキ"],
	"steer_left": [[KEY_A, KEY_LEFT], [], [JOY_AXIS_LEFT_X, -1], "左转向", "ハンドル左"],
	"steer_right": [[KEY_D, KEY_RIGHT], [], [JOY_AXIS_LEFT_X, 1], "右转向", "ハンドル右"],
	"handbrake": [[KEY_SPACE], [JOY_BUTTON_A], [], "驻车制动", "サイドブレーキ"],
	"gear": [[KEY_R], [JOY_BUTTON_DPAD_RIGHT], [], "换挡 D / R", "シフト D / R"],
	"park": [[KEY_P], [], [], "P 挡", "P レンジ"],
	"lights": [[KEY_F], [JOY_BUTTON_DPAD_LEFT], [], "大灯", "ヘッドライト"],
	"blink_left": [[KEY_Q], [JOY_BUTTON_LEFT_SHOULDER], [], "左转向灯", "左ウインカー"],
	"blink_right": [[KEY_E], [JOY_BUTTON_RIGHT_SHOULDER], [], "右转向灯", "右ウインカー"],
	"hazard": [[KEY_X], [], [], "双闪", "ハザード"],
	"horn": [[KEY_H], [JOY_BUTTON_LEFT_STICK], [], "喇叭", "ホーン"],
	"camera": [[KEY_C], [JOY_BUTTON_DPAD_UP], [], "切换视角", "視点切替"],
	"look_back": [[KEY_V], [JOY_BUTTON_RIGHT_STICK], [], "向后看", "後方確認"],
	"door": [[KEY_G], [JOY_BUTTON_X], [], "自动门", "自動ドア"],
	"meter": [[KEY_T], [JOY_BUTTON_Y], [], "计价器", "メーター操作"],
	"off_duty": [[KEY_B], [JOY_BUTTON_BACK], [], "回送／空车", "回送／空車"],
	"phone": [[KEY_TAB], [JOY_BUTTON_DPAD_DOWN], [], "手机", "スマホ"],
	"accept": [[KEY_ENTER, KEY_KP_ENTER], [JOY_BUTTON_DPAD_DOWN], [], "接单／交互", "受注／操作"],
	"reject": [[KEY_BACKSPACE], [JOY_BUTTON_B], [], "拒单", "辞退"],
	"map": [[KEY_M], [JOY_BUTTON_TOUCHPAD], [], "地图", "地図"],
	"pause": [[KEY_ESCAPE], [JOY_BUTTON_START], [], "暂停", "ポーズ"],
	"mouse_steer": [[KEY_Y], [], [], "鼠标转向开关", "マウス操舵切替"],
	"reset_car": [[KEY_F8], [], [], "呼叫拖车复位", "レッカーで復帰"],
	"look_left": [[], [], [JOY_AXIS_RIGHT_X, -1], "", ""],
	"look_right": [[], [], [JOY_AXIS_RIGHT_X, 1], "", ""],
	"look_up": [[], [], [JOY_AXIS_RIGHT_Y, -1], "", ""],
	"look_down": [[], [], [JOY_AXIS_RIGHT_Y, 1], "", ""],
}
const PAD_NAMES := {JOY_BUTTON_A: "✕", JOY_BUTTON_B: "○", JOY_BUTTON_X: "□", JOY_BUTTON_Y: "△", JOY_BUTTON_LEFT_SHOULDER: "L1",
	JOY_BUTTON_RIGHT_SHOULDER: "R1", JOY_BUTTON_LEFT_STICK: "L3", JOY_BUTTON_RIGHT_STICK: "R3", JOY_BUTTON_BACK: "CREATE",
	JOY_BUTTON_START: "OPTIONS", JOY_BUTTON_DPAD_UP: "↑", JOY_BUTTON_DPAD_DOWN: "↓", JOY_BUTTON_DPAD_LEFT: "←", JOY_BUTTON_DPAD_RIGHT: "→",
	JOY_BUTTON_TOUCHPAD: "TOUCH"}

var pad := false                # last used device
var device := -1
var driving := false            # true while the mouse belongs to the camera
var look := Vector2.ZERO        # accumulated mouse motion since last read
var mouse_wheel := 0.0          # virtual wheel position for mouse steering
var _steer := 0.0
var _light := Color.BLACK
var _rumble := Vector2.ZERO
var _rumble_t := 0.0


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	for a: String in MAP:
		_bind(a)
	Input.joy_connection_changed.connect(func(_d: int, _c: bool) -> void: _pick_pad())
	_pick_pad()


func _pick_pad() -> void:
	var l := Input.get_connected_joypads()
	device = l[0] if l.size() else -1
	if device < 0 and pad:
		pad = false
		device_changed.emit(false)


func _bind(a: String) -> void:
	if InputMap.has_action(a):
		InputMap.erase_action(a)
	InputMap.add_action(a, 0.05)
	var m: Array = MAP[a]
	var custom: Array = Settings.binds.get(a, [])
	var keys: Array = [custom[0]] if custom.size() > 0 and custom[0] != 0 else m[0]
	for k: int in keys:
		var e := InputEventKey.new()
		e.physical_keycode = k as Key
		InputMap.action_add_event(a, e)
	var btn: Array = [custom[1]] if custom.size() > 1 and custom[1] >= 0 else m[1]
	for b: int in btn:
		var e := InputEventJoypadButton.new()
		e.button_index = b as JoyButton
		e.device = -1
		InputMap.action_add_event(a, e)
	if m[2].size():
		var e := InputEventJoypadMotion.new()
		e.axis = m[2][0]
		e.axis_value = m[2][1]
		e.device = -1
		InputMap.action_add_event(a, e)


func rebind(a: String, key := 0, button := -1) -> void:
	var c: Array = Settings.binds.get(a, [0, -1])
	if key:
		c[0] = key
	if button >= 0:
		c[1] = button
	Settings.binds[a] = c
	_bind(a)


func reset_binds() -> void:
	Settings.binds = {}
	for a: String in MAP:
		_bind(a)


func label(a: String) -> String:
	return Settings.t(MAP[a][3], MAP[a][4])


## Key or button to show in hints, for the device in use.
func glyph(a: String) -> String:
	var custom: Array = Settings.binds.get(a, [])
	if pad:
		var b: int = custom[1] if custom.size() > 1 and custom[1] >= 0 else (MAP[a][1][0] if MAP[a][1].size() else -1)
		if b >= 0:
			return PAD_NAMES.get(b, str(b))
		return {"throttle": "R2", "brake": "L2", "steer_left": "L⟵", "steer_right": "L⟶"}.get(a, "—")
	var k: int = custom[0] if custom.size() > 0 and custom[0] != 0 else (MAP[a][0][0] if MAP[a][0].size() else 0)
	return OS.get_keycode_string(k as Key) if k else "—"


func _input(e: InputEvent) -> void:
	var was := pad
	if e is InputEventKey or e is InputEventMouseButton or e is InputEventMouseMotion and e.relative.length() > 3.0:
		pad = false
	elif e is InputEventJoypadButton or e is InputEventJoypadMotion and absf(e.axis_value) > 0.35:
		pad = true
		device = e.device
	if was != pad:
		device_changed.emit(pad)
	if e is InputEventMouseMotion and driving:
		if Settings.mouse_steer and not Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT):
			mouse_wheel = clampf(mouse_wheel + e.relative.x * 0.0016 * Settings.mouse_sens, -1.0, 1.0)
		else:
			look += e.relative * 0.0026 * Settings.mouse_sens


func take_look(dt: float) -> Vector2:
	var l := look
	look = Vector2.ZERO
	var s := Input.get_vector("look_left", "look_right", "look_up", "look_down", 0.15)
	l += s * s.length() * dt * 2.8 * Settings.stick_sens
	if Settings.invert_y:
		l.y = -l.y
	return l


## Filtered steering, -1 left .. 1 right.
func steering(dt: float, speed: float) -> float:
	var raw := Input.get_axis("steer_left", "steer_right")
	if pad:
		var m := absf(raw)
		m = clampf((m - Settings.deadzone) / (1.0 - Settings.deadzone), 0.0, 1.0)
		_steer = lerpf(_steer, signf(raw) * pow(m, Settings.steer_linearity), 1.0 - exp(-dt * 16.0))
	elif Settings.mouse_steer:
		_steer = lerpf(_steer, signf(mouse_wheel) * pow(absf(mouse_wheel), 1.3), 1.0 - exp(-dt * 20.0))
	else:
		var rate := lerpf(2.6, 1.1, clampf(speed / 20.0, 0.0, 1.0)) if raw != 0.0 and signf(raw) == signf(_steer) or _steer == 0.0 else 4.2
		_steer = move_toward(_steer, raw, dt * rate)
	return _steer


## Pedals: analogue triggers as they are, keys eased in so that a tap stays gentle.
func pedal(a: String, now: float, dt: float) -> float:
	var v := Input.get_action_strength(a)
	if pad:
		return clampf((v - 0.04) / 0.96, 0.0, 1.0)
	return move_toward(now, v, dt * (1.9 if v > now else 5.0))


func capture(on: bool) -> void:
	driving = on
	if DisplayServer.get_name() != "headless":
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if on else Input.MOUSE_MODE_VISIBLE


func rumble(weak: float, strong: float, time := 0.12) -> void:
	_rumble = Vector2(maxf(_rumble.x, weak), maxf(_rumble.y, strong))
	_rumble_t = maxf(_rumble_t, time)


## Light bar in the colour of the roof sign state.
func light(c: Color) -> void:
	if c != _light and device >= 0:
		_light = c
		Input.set_joy_light(device, c)


func _process(dt: float) -> void:
	if device < 0 or not pad:
		return
	if _rumble_t > 0.0 and Settings.vibration > 0.0:
		Input.start_joy_vibration(device, clampf(_rumble.x * Settings.vibration, 0, 1), clampf(_rumble.y * Settings.vibration, 0, 1), 0.1)
	_rumble_t -= dt
	if _rumble_t <= 0.0:
		_rumble = Vector2.ZERO
