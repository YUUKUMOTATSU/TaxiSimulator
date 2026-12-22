class_name Mats
extends RefCounted
## Shared world materials, created once on the main thread.

const T := "res://assets/textures/"
static var ground: Array[ShaderMaterial] = []
static var facade: ShaderMaterial
static var facade_far: ShaderMaterial
static var roof: ShaderMaterial
static var water: ShaderMaterial
static var prop: ShaderMaterial
static var wire: ShaderMaterial
static var signal_: ShaderMaterial
static var tree_leaf: ShaderMaterial
static var ginkgo_leaf: ShaderMaterial
static var road_text: ShaderMaterial
static var signs: StandardMaterial3D
static var vending: StandardMaterial3D
static var board: ShaderMaterial


static func shader(name: String, params := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = load("res://shaders/%s.gdshader" % name)
	for k in params:
		m.set_shader_parameter(k, params[k])
	return m


static func setup() -> void:
	if facade:
		return
	var tex := func(n: String) -> Texture2D: return load(T + n + ".png")
	var noise: Texture2D = tex.call("noise")
	var wear: Texture2D = tex.call("road_wear")
	for k in 9:
		var t: String = ["asphalt", "pavers", "asphalt", "grass", "asphalt", "asphalt", "asphalt", "asphalt", "asphalt"][k]
		ground.append(shader("ground", {"kind": k, "tex": tex.call(t), "tex_n": tex.call(t + "_n"), "noise": noise, "wear": wear}))
	facade = shader("facade", {"noise": noise})
	facade_far = shader("facade", {"noise": noise, "far": true})
	roof = shader("roof", {"noise": noise})
	water = shader("water", {"noise": noise})
	prop = shader("prop")
	wire = shader("wire")
	signal_ = shader("signal")
	tree_leaf = shader("foliage", {"tex": tex.call("leaves")})
	ginkgo_leaf = shader("foliage", {"tex": tex.call("leaves"), "ginkgo": 1.0})
	road_text = shader("road_text", {"tex": tex.call("road_text")})
	board = shader("board")
	signs = StandardMaterial3D.new()
	signs.albedo_texture = tex.call("signs")
	signs.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
	signs.roughness = 0.4
	signs.emission_enabled = true
	signs.emission_texture = signs.albedo_texture
	signs.emission_energy_multiplier = 0.05
	vending = StandardMaterial3D.new()
	vending.albedo_texture = tex.call("vending")
	vending.roughness = 0.25
	vending.emission_enabled = true
	vending.emission_texture = vending.albedo_texture
	vending.emission_energy_multiplier = 0.55
