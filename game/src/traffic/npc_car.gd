class_name NpcCar
extends AnimatableBody3D
## One vehicle of the background traffic.

var model: CarModel
var path: LanePath
var s := 0.0
var v := 0.0
var length := 4.5
var width := 1.75
var half := 2.2
var desire := 1.0               # how fast compared with the limit
var acc := 0.0
var steer := 0.0
var turn := 0
var wait := 0.0                 # time spent standing
var hold := 0.0                 # time stopped at the current stop sign
var passed := {}
var think := 0.0
var target_gap := 999.0
var gap_v := 0.0
var stop_at := 999.0
var honk := 0.0
var push := 0.0                 # seconds left of ignoring crossing traffic to clear a gridlock
var taxi := false
var braking := false
var fwd := Vector3.FORWARD
var parked := false
var _spin := 0.0
var _lamp := 0.0
var _pitch := 0.0
var _far := false
var _pool: MeshInstance3D
static var _pool_mesh: PlaneMesh


func setup(id: String, livery: String, tint: Color, plate: int) -> void:
	model = CarModel.new().build(id, livery, false, plate, randi() % 6)
	add_child(model)
	length = model.spec.length
	width = model.spec.width
	half = length * 0.5
	if tint.a > 0.0:
		model.set_tint(tint)
	collision_layer = 8
	collision_mask = 0
	sync_to_physics = false
	var c := CollisionShape3D.new()
	var b := BoxShape3D.new()
	b.size = Vector3(width * 0.95, model.spec.height * 0.7, length * 0.96)
	c.shape = b
	c.position = Vector3(0, model.spec.height * 0.5, -(model.spec.front + model.spec.rear) * 0.5)
	add_child(c)
	if _pool_mesh == null:
		_pool_mesh = PlaneMesh.new()
		_pool_mesh.size = Vector2(6.4, 17.0)
		_pool_mesh.material = Mats.shader("head_pool")
	_pool = MeshInstance3D.new()
	_pool.mesh = _pool_mesh
	_pool.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_pool.visibility_range_end = 160.0
	# the wide far end of the beam lies ahead of the car
	_pool.position = Vector3(0, 0, -float(model.spec.front) - 8.5)
	_pool.rotation.y = PI
	_pool.visible = false
	add_child(_pool)


func apply(dt: float, near: bool) -> void:
	var p := path.at(s)
	var wb: float = model.spec.wheelbase * 0.5
	var a := path.at(s + wb)
	var b := path.at(maxf(s - wb, 0.0))
	var d := a - b
	if d.length_squared() > 0.01:
		fwd = d.normalized()
	var o := (a + b) * 0.5
	var bs := Basis.looking_at(fwd, Vector3.UP)
	_pitch = lerpf(_pitch, clampf(acc * 0.008, -0.03, 0.02), 1.0 - exp(-dt * 5.0))
	global_transform = Transform3D(bs, o.lerp(p, 0.3))
	if near:
		model.rotation.x = _pitch
		_spin = fposmod(_spin + v / model.spec.tyre * dt, TAU)
		var nd := path.dir(s + wb + 1.0)
		steer = lerpf(steer, clampf(fwd.signed_angle_to(nd, Vector3.UP) * 1.6, -0.6, 0.6), 1.0 - exp(-dt * 8.0))
		for i in 4:
			model.set_wheel(i, model.spec.tyre, steer if i < 2 else 0.0, _spin)


func lamps(dt: float, night: bool, t: float) -> void:
	_lamp -= dt
	if _lamp > 0.0:
		return
	_lamp = 0.12
	var on := 1.0 if fmod(t, 0.72) < 0.36 else 0.0
	var l := on if turn == RoadGraph.LEFT or parked else 0.0
	var r := on if turn == RoadGraph.RIGHT or parked else 0.0
	_pool.visible = night
	model.set_lights(Vector4(1.0 if night else 0.0, 1.0 if braking else (0.2 if night else 0.0), l, r))
