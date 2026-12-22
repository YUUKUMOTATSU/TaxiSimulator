extends Node
## Every destination must be reachable by road: -- route_test region pairs
func run(a: PackedStringArray) -> int:
	var c := City.new()
	add_child(c)
	var t1 := Time.get_ticks_msec()
	c.load_region(a[0])
	print(a[0], ": load ", Time.get_ticks_msec() - t1, " ms, ", c.meta.dest.size(), " places, ", c.meta.stands.size(), " ranks of ", MapPack.open(a[0]).meta.dest.size(), "/", MapPack.open(a[0]).meta.stands.size())
	c.set_process(false)
	var g := c.graph
	var list: Array = c.meta.dest
	var fail := {}
	var n := int(a[1]) if a.size() > 1 else 60
	seed(3)
	var t0 := Time.get_ticks_msec()
	var worst := 0
	var done := 0
	for i in n:
		var p: Dictionary = list[randi() % list.size()]
		var q: Dictionary = list[randi() % list.size()]
		var t := Time.get_ticks_msec()
		var r := g.route(Locator.way_of(p), Locator.s_of(g, p), Locator.way_of(q), Locator.s_of(g, q), true)
		worst = maxi(worst, Time.get_ticks_msec() - t)
		done += 1
		if r.is_empty():
			for x: Array in [["from", p], ["to", q]]:
				var k := "%s %s" % x.map(func(v: Variant) -> String: return v if v is String else v.n)
				fail[k] = fail.get(k, 0) + 1
		if Time.get_ticks_msec() - t0 > 40000:
			break
	print(a[0], ": ", done, " pairs, failed ", fail, "  mean ms ", (Time.get_ticks_msec() - t0) / done, " worst ", worst)
	return fail.size()
