class_name Showroom
extends SubViewportContainer
## Turntable view of a car for the depot screens.

var _v := SubViewport.new()
var _car: CarModel
var _pivot := Node3D.new()
var _key := ""
var _cam := Camera3D.new()


func _ready() -> void:
	stretch = true
	mouse_filter = MOUSE_FILTER_IGNORE
	_v.own_world_3d = true
	_v.msaa_3d = Viewport.MSAA_4X
	_v.transparent_bg = false
	add_child(_v)
	var we := WorldEnvironment.new()
	var e := Environment.new()
	e.fog_enabled = true
	e.fog_light_color = Color(0.05, 0.06, 0.08)
	e.fog_density = 0.035
	e.fog_sky_affect = 0.0
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.05, 0.06, 0.08)
	var sky := Sky.new()
	var pm := ProceduralSkyMaterial.new()
	pm.sky_top_color = Color(0.85, 0.88, 0.95)
	pm.sky_horizon_color = Color(0.16, 0.18, 0.22)
	pm.ground_horizon_color = Color(0.10, 0.11, 0.13)
	pm.ground_bottom_color = Color(0.03, 0.03, 0.035)
	pm.sky_curve = 0.35
	sky.sky_material = pm
	e.sky = sky
	e.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	e.ambient_light_energy = 0.7
	e.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	e.tonemap_mode = Environment.TONE_MAPPER_AGX
	e.adjustment_enabled = true
	e.adjustment_contrast = 1.1
	e.adjustment_saturation = 1.15
	we.environment = e
	_v.add_child(we)
	var key := SpotLight3D.new()
	key.position = Vector3(-4, 5.5, -4)
	key.look_at_from_position(key.position, Vector3(0, 0.4, 0))
	key.light_energy = 9.0
	key.spot_range = 14.0
	key.spot_angle = 42.0
	key.shadow_enabled = true
	_v.add_child(key)
	var rim := SpotLight3D.new()
	rim.look_at_from_position(Vector3(4.5, 3.5, 4.5), Vector3(0, 0.6, 0))
	rim.light_energy = 7.0
	rim.spot_range = 14.0
	rim.spot_angle = 45.0
	rim.light_color = Color(0.75, 0.85, 1.0)
	_v.add_child(rim)
	var f := MeshInstance3D.new()
	var pl := PlaneMesh.new()
	pl.size = Vector2(300, 300)
	f.mesh = pl
	f.material_override = CarModel._std(Color(0.055, 0.058, 0.066), 0.55)
	_v.add_child(f)
	_v.add_child(_pivot)
	_cam.fov = 32
	_v.add_child(_cam)
	_cam.look_at_from_position(Vector3(-4.6, 1.75, -7.0), Vector3(0, 0.62, 0))
	_cam.make_current()


func show_car(id: String, livery: String, plate := 0, company := 0) -> void:
	var k := "%s|%s" % [id, livery]
	if k == _key:
		return
	_key = k
	if _car:
		_car.queue_free()
	_car = CarModel.new().build(id, livery, true, plate, company)
	_car.set_lights(Vector4(0.35, 0.2, 0, 0))
	_car.set_sign(0)
	_car.set_andon(true)
	_pivot.add_child(_car)


func _process(dt: float) -> void:
	_pivot.rotation.y += dt * 0.18
