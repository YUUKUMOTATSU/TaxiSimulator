extends Node3D
## godot --path game res://tests/car_view.tscn -- model=jpntaxi livery=indigo out=/tmp/x
var args := {}

func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=")
		args[kv[0]] = kv[1]
	RenderingServer.global_shader_parameter_add("rain_amount", RenderingServer.GLOBAL_VAR_TYPE_FLOAT, 0.0)
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_SKY
	var sky := Sky.new()
	var pm := ProceduralSkyMaterial.new()
	pm.sky_top_color = Color(0.22, 0.42, 0.75)
	pm.sky_horizon_color = Color(0.75, 0.82, 0.88)
	pm.ground_horizon_color = Color(0.5, 0.5, 0.48)
	pm.ground_bottom_color = Color(0.15, 0.15, 0.15)
	sky.sky_material = pm
	e.sky = sky
	e.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	e.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	e.tonemap_mode = Environment.TONE_MAPPER_AGX
	e.ssao_enabled = true
	env.environment = e
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-42, 150, 0)
	sun.shadow_enabled = true
	sun.light_energy = 1.5
	add_child(sun)
	var g := MeshInstance3D.new()
	var pl := PlaneMesh.new()
	pl.size = Vector2(60, 60)
	g.mesh = pl
	g.material_override = CarModel._std(Color(0.16, 0.16, 0.165), 0.9)
	add_child(g)
	var car := CarModel.new().build(args.get("model", "jpntaxi"), args.get("livery", "indigo"), args.get("detail", "1") == "1", 3, 0)
	add_child(car)
	var lights := Vector4(0, 0.2, 0, 0)
	if args.has("lit"): lights = Vector4(1, 1, 1, 0)
	car.set_lights(lights)
	car.set_door(float(args.get("door", "0")))
	if args.has("steer"):
		car.set_wheel(0, car.spec.tyre, 0.4, 0.3)
		car.set_wheel(1, car.spec.tyre, 0.4, 0.3)
	var cam := Camera3D.new()
	cam.fov = 38
	add_child(cam)
	var L: float = car.spec.length
	var h: float = car.spec.height
	var views := {
		"front": [Vector3(-L * 0.62, h * 0.85, -L * 0.98), Vector3(0, h * 0.42, 0)],
		"rear": [Vector3(-L * 0.66, h * 0.95, L * 0.98), Vector3(0, h * 0.42, 0)],
		"side": [Vector3(-L * 1.6, h * 0.55, 0), Vector3(0, h * 0.45, 0)],
	}
	if car.spec.has("eye"):
		var eye := Vector3(car.spec.eye[0], car.spec.eye[1], car.spec.eye[2])
		views["cabin"] = [eye, eye + Vector3(-0.12, -0.16, -1)]
	var want: PackedStringArray = args.get("views", "front,rear,side,cabin").split(",")
	for v in want:
		if not views.has(v): continue
		cam.fov = 70 if v == "cabin" else 38
		cam.near = 0.03
		cam.look_at_from_position(views[v][0], views[v][1])
		for i in int(args.get("frames", "12")):
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("%s_%s_%s.png" % [args.get("out", "/tmp/car"), args.get("model", "jpntaxi"), v])
	get_tree().quit()
