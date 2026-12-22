extends Node
## Player options, stored in user://settings.cfg.

signal changed

const FILE := "user://settings.cfg"
var lang := "zh"
var quality := 2                # 0 low .. 3 ultra
var view_tiles := 4
var scale := 1.0                # 3D resolution scale
var fullscreen := false
var vsync := true
var mirrors := true
var traffic := 1.0
var fov := 72.0
var mouse_sens := 1.0
var stick_sens := 1.0
var invert_y := false
var vibration := 1.0
var deadzone := 0.08
var steer_linearity := 1.6
var mouse_steer := false
var auto_meter := false         # assist: the meter follows the ride by itself
var auto_door := true
var auto_blinker := true
var fines := true
var time_scale := 6.0
var vol := {"master": 0.9, "engine": 0.8, "world": 0.8, "ui": 0.8}
var binds := {}                 # action -> [keycode, joy string]

const SAVED := ["lang", "quality", "view_tiles", "scale", "fullscreen", "vsync", "mirrors", "traffic", "fov", "mouse_sens",
	"stick_sens", "invert_y", "vibration", "deadzone", "steer_linearity", "mouse_steer", "auto_meter", "auto_door",
	"auto_blinker", "fines", "time_scale", "vol", "binds"]


func _ready() -> void:
	var c := ConfigFile.new()
	if c.load(FILE) == OK:
		for k in SAVED:
			set(k, c.get_value("s", k, get(k)))
	else:
		lang = "ja" if OS.get_locale_language() == "ja" else "zh"
	apply()


func save() -> void:
	var c := ConfigFile.new()
	for k in SAVED:
		c.set_value("s", k, get(k))
	c.save(FILE)
	apply()
	changed.emit()


func apply() -> void:
	if DisplayServer.get_name() == "headless":
		return
	if not OS.get_cmdline_args().has("--resolution"):
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN if fullscreen else DisplayServer.WINDOW_MODE_WINDOWED)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if vsync else DisplayServer.VSYNC_DISABLED)
	var v := get_tree().root
	v.scaling_3d_scale = scale
	v.scaling_3d_mode = Viewport.SCALING_3D_MODE_FSR2 if scale < 0.99 else Viewport.SCALING_3D_MODE_BILINEAR
	v.use_taa = quality >= 1 and scale > 0.99
	v.msaa_3d = Viewport.MSAA_2X if quality >= 3 else Viewport.MSAA_DISABLED
	v.screen_space_aa = Viewport.SCREEN_SPACE_AA_FXAA if quality == 0 else Viewport.SCREEN_SPACE_AA_DISABLED
	RenderingServer.directional_shadow_atlas_set_size([1024, 2048, 4096, 8192][quality], true)
	AudioServer.set_bus_volume_db(0, linear_to_db(vol.master))


## Text in the current language.
func t(zh: String, ja: String) -> String:
	return ja if lang == "ja" else zh


## Localised entry of a {"zh":…, "ja":…} table.
func pick(d: Dictionary) -> String:
	return d.get(lang, d.get("ja", ""))
