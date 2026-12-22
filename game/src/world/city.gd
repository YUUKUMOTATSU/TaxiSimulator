class_name City
extends Node3D
## Streams the map around a focus point and owns everything static in the world.

signal ready_around

const TILE := 256.0
var region := ""
var pack: MapPack
var meta: Dictionary
var graph: RoadGraph
var terrain: Terrain
var sky: CityEnvironment
var view_tiles := 4             # full geometry radius
var detail_tiles := 1
var focus := Vector3.ZERO
var _tiles := {}                # Vector2i -> {base, detail, job}
var _done: Array[Array] = []
var _lock := Mutex.new()
var _jobs := 0
var _order: Array[Vector2i] = []
var _last := Vector2i(1 << 20, 0)
var _mask: Image
var _mask_tex: ImageTexture
var _lamps: Array[Light3D] = []
var _lamp_t := 0.0
var _announced := false
var _quit := false
var bulk := true                 # take every finished tile at once (loading screen)


func load_region(id: String) -> bool:
	region = id
	pack = MapPack.open(id)
	if pack == null:
		return false
	meta = pack.meta
	Props.setup()
	SignText.setup()
	terrain = Terrain.new(meta, pack.block("terrain"))
	graph = RoadGraph.new(pack.block("graph"))
	Signals.graph = graph
	# nobody asks for a trip to a place no ordinary road leads to
	var base: Dictionary = meta.garage if meta.garage is Dictionary else meta.garage[0]
	var core := graph.core(Locator.way_of(base))
	for k: String in ["dest", "stands"]:
		meta[k] = (meta[k] as Array).filter(func(x: Dictionary) -> bool: return core[Locator.way_of(x)] == 3)
	sky = CityEnvironment.new()
	add_child(sky)
	_mask = Image.create_empty(int(meta.nx), int(meta.nz), false, Image.FORMAT_R8)
	_mask_tex = ImageTexture.create_from_image(_mask)
	Mats.facade_far.set_shader_parameter("loaded", _mask_tex)
	add_child(FarView.build(self))
	Landmarks.build(self)
	for i in 28:
		var l := SpotLight3D.new()
		l.rotation = Vector3(-PI / 2, 0, 0)
		l.spot_range = 15.0
		l.spot_angle = 68.0
		l.spot_attenuation = 0.9
		l.spot_angle_attenuation = 0.8
		l.light_color = Color(1.0, 0.90, 0.76)
		l.visible = false
		add_child(l)
		_lamps.append(l)
	return true


func _exit_tree() -> void:
	_quit = true
	while _jobs > 0:
		OS.delay_msec(5)
		_collect(true)


func tile_of(p: Vector3) -> Vector2i:
	return Vector2i(floori((p.x - meta.x0) / TILE), floori((p.z - meta.z0) / TILE))


## Height of the ground, ignoring anything elevated.
func ground(p: Vector3) -> float:
	return terrain.height(p.x, p.z)


func has_collision_at(p: Vector3) -> bool:
	var t: Dictionary = _tiles.get(tile_of(p), {})
	return t.has("detail")


func _process(dt: float) -> void:
	if pack == null:
		return
	RenderingServer.global_shader_parameter_set("signal_time", Signals.time)
	var c := tile_of(focus)
	if c != _last:
		_last = c
		_plan(c)
	_start_jobs()
	_collect(false)
	_lamp_t -= dt
	if _lamp_t <= 0.0:
		_lamp_t = 0.35
		_place_lamps()


func _plan(c: Vector2i) -> void:
	_order.clear()
	var r := view_tiles
	for z in range(c.y - r, c.y + r + 1):
		for x in range(c.x - r, c.x + r + 1):
			var k := Vector2i(x, z)
			if x >= 0 and z >= 0 and x < int(meta.nx) and z < int(meta.nz) and (k - c).length() < r + 0.6:
				_order.append(k)
	_order.sort_custom(func(a: Vector2i, b: Vector2i) -> bool: return (a - c).length_squared() < (b - c).length_squared())
	for k: Vector2i in _tiles.keys():
		var t: Dictionary = _tiles[k]
		var d := (k - c).length()
		if d > r + 1.5 and not t.get("job", false):
			for n in ["base", "detail"]:
				if t.has(n) and t[n]:
					t[n].queue_free()
			_tiles.erase(k)
			_set_mask(k, false)
		elif t.get("detail") and maxi(absi(k.x - c.x), absi(k.y - c.y)) > detail_tiles + 1:
			t.detail.queue_free()
			t.erase("detail")


func _set_mask(k: Vector2i, on: bool) -> void:
	_mask.set_pixel(k.x, k.y, Color.WHITE if on else Color.BLACK)
	_mask_tex.update(_mask)


func _start_jobs() -> void:
	if _quit:
		return
	var limit := maxi(OS.get_processor_count() - 2, 2)
	for k in _order:
		if _jobs >= limit:
			return
		var t: Dictionary = _tiles.get(k, {})
		if t.get("job", false):
			continue
		var near := maxi(absi(k.x - _last.x), absi(k.y - _last.y)) <= detail_tiles
		var want_base := not t.has("base")
		var want_detail := near and not t.has("detail")
		if want_base or want_detail:
			t.job = true
			_tiles[k] = t
			_jobs += 1
			WorkerThreadPool.add_task(_build.bind(k, want_base, want_detail), near)


func _build(k: Vector2i, base: bool, detail: bool) -> void:
	var o := Vector3(meta.x0 + k.x * TILE, 0, meta.z0 + k.y * TILE)
	var b := TileBuilder.new(terrain, o, pack.block("%d_%d" % [k.x, k.y]))
	var nb: Node3D = b.base() if base else null
	var nd: Node3D = null
	if detail:
		nd = b.detail()
		var s := SignText.build(b.d)
		if s:
			nd.add_child(s)
	_lock.lock()
	_done.append([k, nb, nd])
	_lock.unlock()


func _collect(drop: bool) -> void:
	_lock.lock()
	var got := _done
	if got.size() > 1 and not drop and not bulk:
		got = [_done.pop_front()]
	else:
		_done = []
	_lock.unlock()
	for g in got:
		_jobs -= 1
		var t: Dictionary = _tiles.get(g[0], {})
		t.job = false
		for i in 2:
			var n: Node3D = g[1 + i]
			if n:
				if drop:
					n.free()
				else:
					add_child(n)
					t[["base", "detail"][i]] = n
		if g[1] and not drop:
			_set_mask(g[0], true)
		_tiles[g[0]] = t
	if not _announced and not drop and loaded_near():
		_announced = true
		ready_around.emit()


## True once the player's surroundings are drivable.
func loaded_near() -> bool:
	for z in range(-detail_tiles, detail_tiles + 1):
		for x in range(-detail_tiles, detail_tiles + 1):
			var k := _last + Vector2i(x, z)
			if k.x < 0 or k.y < 0 or k.x >= int(meta.nx) or k.y >= int(meta.nz):
				continue
			if not _tiles.get(k, {}).has("detail") or not _tiles[k].has("base"):
				return false
	return true


func progress() -> float:
	var n := 0
	for k in _order:
		if _tiles.get(k, {}).has("base"):
			n += 1
	return float(n) / maxf(_order.size(), 1.0)


func _place_lamps() -> void:
	var on := sky.night > 0.15
	if not on:
		for l in _lamps:
			l.visible = false
		return
	var c := tile_of(focus)
	var near: Array[Array] = []
	for z in range(-1, 2):
		for x in range(-1, 2):
			var t: Dictionary = _tiles.get(c + Vector2i(x, z), {})
			if t.get("detail") == null:
				continue
			for p: Vector3 in t.detail.get_meta("lamps", PackedVector3Array()):
				var d := p.distance_squared_to(focus)
				if d < 95.0 * 95.0:
					near.append([d, p])
	near.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	for i in _lamps.size():
		var l := _lamps[i]
		l.visible = i < near.size()
		if l.visible:
			l.position = near[i][1]
			var h: float = near[i][1].y - terrain.height(near[i][1].x, near[i][1].z)
			l.spot_range = h * 2.5
			var fade := 1.0 - smoothstep(65.0, 95.0, sqrt(near[i][0]))
			l.light_energy = (26.0 if h > 7.0 else 9.0) * sky.night * fade
