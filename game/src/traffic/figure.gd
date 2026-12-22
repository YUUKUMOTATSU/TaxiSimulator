class_name Figure
extends MeshInstance3D
## One person. All surfaces are merged so that a figure costs one draw call.

const KINDS := ["suit_m", "casual_m", "coat_m", "suit_f", "skirt_f", "coat_f", "cap_m", "travel_f"]
const SLOTS := {"skin": 0, "hair": 1, "top": 2, "bottom": 3, "shoe": 4, "shirt": 5, "tie": 6, "bag": 7, "tights": 8, "eye": 9}
static var _mesh := {}
static var _mat: ShaderMaterial
var kind := ""
var phase := 0.0
var stride := 0.0
var arm := 0.0
var sit := 0.0


static func mesh_of(k: String) -> Mesh:
	if _mesh.has(k):
		return _mesh[k]
	var root: Node3D = (load("res://assets/people/%s.glb" % k) as PackedScene).instantiate()
	var src: Mesh = (root.get_child(0) as MeshInstance3D).mesh
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var uv := PackedVector2Array()
	var c := PackedColorArray()
	var idx := PackedInt32Array()
	for i in src.get_surface_count():
		var a := src.surface_get_arrays(i)
		var o := v.size()
		var slot := Color(SLOTS.get(src.surface_get_material(i).resource_name, 9) / 16.0, 0, 0)
		v.append_array(a[Mesh.ARRAY_VERTEX])
		n.append_array(a[Mesh.ARRAY_NORMAL])
		uv.append_array(a[Mesh.ARRAY_TEX_UV])
		for _k in a[Mesh.ARRAY_VERTEX].size():
			c.append(slot)
		for q: int in a[Mesh.ARRAY_INDEX]:
			idx.append(q + o)
	root.free()
	var arr := []
	arr.resize(Mesh.ARRAY_MAX)
	arr[Mesh.ARRAY_VERTEX] = v
	arr[Mesh.ARRAY_NORMAL] = n
	arr[Mesh.ARRAY_TEX_UV] = uv
	arr[Mesh.ARRAY_COLOR] = c
	arr[Mesh.ARRAY_INDEX] = idx
	var im := ImporterMesh.new()
	im.add_surface(Mesh.PRIMITIVE_TRIANGLES, arr)
	im.generate_lods(60.0, 25.0, [])
	_mesh[k] = im.get_mesh()
	return _mesh[k]


func make(k := "", look := Vector4(-1, 0, 0, 0)) -> Figure:
	kind = k if k else KINDS[randi() % KINDS.size()]
	mesh = mesh_of(kind)
	if _mat == null:
		_mat = ShaderMaterial.new()
		_mat.shader = load("res://shaders/person.gdshader")
	material_override = _mat
	custom_aabb = AABB(Vector3(-0.8, -0.1, -0.9), Vector3(1.6, 2.4, 1.8))
	if look.x < 0.0:
		var suit := kind.begins_with("suit")
		look = Vector4(randi() % 4, [0, 1, 2, 0][randi() % 4] if suit else randi() % 12, randi() % 8, [0, 0, 0, 1, 1, 2, 3][randi() % 7])
		if suit:
			look.z = [0, 1, 3][int(look.y) % 3]
	set_instance_shader_parameter("look", look)
	scale = Vector3.ONE * (randf_range(0.97, 1.05) if kind.ends_with("_m") else randf_range(0.90, 0.98))
	visibility_range_end = 170.0
	return self


## arm: + raises the right arm, - the left.
func set_pose(p_phase: float, p_stride: float, p_arm := 0.0, p_sit := 0.0) -> void:
	phase = p_phase
	stride = p_stride
	arm = p_arm
	sit = p_sit
	set_instance_shader_parameter("pose", Vector4(phase, stride, arm, sit))


## The free hand is the one without the briefcase.
func hail_side() -> float:
	return -1.0 if kind == "suit_m" else 1.0


func face(d: Vector3, t := 1.0) -> void:
	var want := atan2(-d.x, -d.z)
	rotation.y = lerp_angle(rotation.y, want, t)


## Walks towards a point; true once there.
func walk_to(q: Vector3, dt: float, v := 1.35) -> bool:
	var r := q - position
	r.y = 0.0
	var d := r.length()
	if d < 0.12:
		position = Vector3(position.x, lerpf(position.y, q.y, 0.5), position.z)
		set_pose(phase, move_toward(stride, 0.0, dt * 3.0), arm)
		return true
	var m := minf(v * dt, d)
	position += r / d * m
	position.y = move_toward(position.y, q.y, dt * 0.8)
	face(r, 1.0 - exp(-dt * 9.0))
	set_pose(fposmod(phase + m * 2.35, TAU), lerpf(stride, 0.42 * v / 1.35, 1.0 - exp(-dt * 6.0)), arm)
	return false
