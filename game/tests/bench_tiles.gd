extends Node
## Single-thread cost of building a tile.

func run(_args: PackedStringArray) -> int:
	Props.setup()
	SignText.setup()
	var pack := MapPack.open("tokyo")
	var ter := Terrain.new(pack.meta, pack.block("terrain"))
	Signals.graph = RoadGraph.new(pack.block("graph"))
	var c := Vector2i(int((139.765 - pack.meta.origin[0]) * pack.meta.scale[0] - pack.meta.x0) / 256, int(-(35.672 - pack.meta.origin[1]) * pack.meta.scale[1] - pack.meta.z0) / 256)
	var t := [0, 0, 0, 0]
	for z in 3:
		for x in 3:
			var k := c + Vector2i(x, z)
			var a := Time.get_ticks_usec()
			var d := pack.block("%d_%d" % [k.x, k.y])
			var b := Time.get_ticks_usec()
			var tb := TileBuilder.new(ter, Vector3.ZERO, d)
			tb.base().free()
			var e := Time.get_ticks_usec()
			tb.detail().free()
			var f := Time.get_ticks_usec()
			var s := SignText.build(d)
			if s: s.free()
			var g := Time.get_ticks_usec()
			t[0] += b - a; t[1] += e - b; t[2] += f - e; t[3] += g - f
	print("ms per tile: read %.1f base %.1f detail %.1f signs %.1f" % [t[0] / 9e3, t[1] / 9e3, t[2] / 9e3, t[3] / 9e3])
	return 0
