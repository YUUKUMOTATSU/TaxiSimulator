class_name CityEnvironment
extends Node3D
## Sun, sky, weather and exposure. World feeds it the clock.

const LAT := deg_to_rad(35.68)

var env := Environment.new()
var sun := DirectionalLight3D.new()
var moon := DirectionalLight3D.new()
var rain := GPUParticles3D.new()
var _sky: ShaderMaterial
var hour := 12.0
var day_of_year := 312
var cloud := 0.3
var rain_now := 0.0
var wet := 0.0
var night := 0.0
var flash := 0.0
var target_cloud := 0.3
var target_rain := 0.0


func _ready() -> void:
	add_to_group("city_env")
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	_sky = Mats.shader("sky", {"noise": load("res://assets/textures/noise.png")})
	var sky := Sky.new()
	sky.sky_material = _sky
	sky.radiance_size = Sky.RADIANCE_SIZE_128
	sky.process_mode = Sky.PROCESS_MODE_INCREMENTAL
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.glow_enabled = true
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SCREEN
	env.glow_hdr_threshold = 1.1
	env.glow_intensity = 0.55
	env.glow_bloom = 0.02
	env.fog_enabled = true
	env.fog_mode = Environment.FOG_MODE_EXPONENTIAL
	env.fog_aerial_perspective = 0.75
	env.fog_sky_affect = 0.0
	env.adjustment_enabled = true
	env.adjustment_saturation = 1.22
	env.adjustment_contrast = 1.14
	env.ambient_light_color = Color(0.62, 0.60, 0.58)
	env.ambient_light_sky_contribution = 0.55
	sun.shadow_enabled = true
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun.directional_shadow_max_distance = 260.0
	sun.directional_shadow_split_1 = 0.06
	sun.directional_shadow_split_2 = 0.18
	sun.directional_shadow_split_3 = 0.45
	sun.directional_shadow_blend_splits = true
	sun.light_angular_distance = 0.5
	sun.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
	add_child(sun)
	moon.light_color = Color(0.55, 0.65, 0.9)
	moon.rotation = Vector3(-0.9, 0.7, 0)
	moon.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
	add_child(moon)
	_rain()
	apply_quality(2)
	refresh()


## 0 low, 1 medium, 2 high, 3 ultra
func apply_quality(q: int) -> void:
	env.ssao_enabled = q >= 1
	env.ssao_radius = 1.6
	env.ssao_intensity = 2.0
	env.ssil_enabled = q >= 3
	env.ssr_enabled = q >= 2
	env.ssr_max_steps = 48 if q < 3 else 96
	env.ssr_fade_in = 0.15
	env.ssr_fade_out = 2.0
	env.volumetric_fog_enabled = q >= 3
	env.volumetric_fog_density = 0.004
	env.volumetric_fog_length = 120.0
	sun.directional_shadow_max_distance = [120.0, 180.0, 260.0, 380.0][q]


func _rain() -> void:
	var pm := ParticleProcessMaterial.new()
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	pm.emission_box_extents = Vector3(14, 0.5, 14)
	pm.direction = Vector3(0.05, -1, 0.02)
	pm.spread = 1.5
	pm.initial_velocity_min = 15.0
	pm.initial_velocity_max = 18.0
	pm.gravity = Vector3.ZERO
	rain.process_material = pm
	rain.amount = 9000
	rain.preprocess = 0.8
	rain.lifetime = 0.8
	rain.local_coords = false
	rain.visibility_aabb = AABB(Vector3(-20, -20, -20), Vector3(40, 40, 40))
	var q := QuadMesh.new()
	q.size = Vector2(0.008, 0.42)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.albedo_color = Color(0.75, 0.8, 0.85, 0.30)
	m.distance_fade_mode = BaseMaterial3D.DISTANCE_FADE_PIXEL_ALPHA
	m.distance_fade_min_distance = 1.0
	m.distance_fade_max_distance = 4.0
	m.billboard_mode = BaseMaterial3D.BILLBOARD_FIXED_Y
	q.material = m
	rain.draw_pass_1 = q
	rain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	rain.emitting = false
	add_child(rain)


func set_weather(c: float, r: float, instant := false) -> void:
	target_cloud = c
	target_rain = r
	if instant:
		cloud = c
		rain_now = r
		wet = r
		refresh()


func sun_vector() -> Vector3:
	var dec := deg_to_rad(23.44) * sin(TAU * (day_of_year - 81) / 365.0)
	# Tokyo is a little east of the zone meridian
	var ha := (hour + 0.32 - 12.0) * PI / 12.0
	var alt := asin(sin(LAT) * sin(dec) + cos(LAT) * cos(dec) * cos(ha))
	var az := atan2(-cos(dec) * sin(ha), sin(dec) * cos(LAT) - cos(dec) * sin(LAT) * cos(ha))  # from north, + east
	return Vector3(sin(az) * cos(alt), sin(alt), -cos(az) * cos(alt))


func step(dt: float, cam: Vector3) -> void:
	cloud = move_toward(cloud, target_cloud, dt * 0.02)
	rain_now = move_toward(rain_now, target_rain, dt * 0.04)
	wet = move_toward(wet, 1.0 if rain_now > 0.05 else 0.0, dt * (0.03 * maxf(rain_now, 0.4) if rain_now > 0.05 else 0.004))
	rain.global_position = cam + Vector3(0, 8, 0)
	refresh()


func refresh() -> void:
	var s := sun_vector()
	night = smoothstep(0.10, -0.09, s.y)
	var over := smoothstep(0.55, 0.95, cloud)
	night = clampf(night + over * 0.10, 0.0, 1.0)
	_sky.set_shader_parameter("sun_dir", s)
	_sky.set_shader_parameter("cloud", cloud)
	var up := maxf(s.y, 0.0)
	sun.visible = s.y > -0.03
	if sun.visible:
		sun.look_at_from_position(Vector3.ZERO, -s, Vector3.UP if absf(s.y) < 0.99 else Vector3.RIGHT)
	var warm := smoothstep(0.0, 0.45, up)
	sun.light_color = Color(1.0, lerpf(0.52, 0.955, warm), lerpf(0.26, 0.88, warm))
	sun.light_energy = smoothstep(-0.03, 0.22, s.y) * lerpf(3.4, 0.12, over)
	moon.light_energy = 0.04 * night
	moon.visible = night > 0.5
	env.ambient_light_energy = lerpf(lerpf(0.75, 1.0, over), 0.42, night)
	env.background_energy_multiplier = 1.0
	env.tonemap_exposure = lerpf(1.0, 1.7, night)
	env.fog_light_color = Color(0.60, 0.68, 0.78).lerp(Color(0.055, 0.046, 0.045), night).lerp(Color(0.72, 0.50, 0.38), (1.0 - absf(s.y - 0.05) * 6.0) * 0.6 if absf(s.y - 0.05) < 0.16 else 0.0)
	env.fog_density = lerpf(0.00016, 0.0011, clampf(rain_now, 0, 1)) + over * 0.0001
	env.glow_intensity = lerpf(0.35, 0.8, night)
	rain.emitting = rain_now > 0.05
	rain.amount_ratio = clampf(rain_now, 0.05, 1.0)
	var rs := RenderingServer
	rs.global_shader_parameter_set("night", night)
	rs.global_shader_parameter_set("rain_amount", rain_now)
	rs.global_shader_parameter_set("wetness", wet)
	# windows go dark towards the small hours
	var h := fposmod(hour - 17.0, 24.0)
	var share := smoothstep(0.0, 2.0, h) * (1.0 - 0.72 * smoothstep(5.0, 9.0, h)) if h < 14.0 else 0.35
	rs.global_shader_parameter_set("lit_share", 0.12 + 0.46 * share)
