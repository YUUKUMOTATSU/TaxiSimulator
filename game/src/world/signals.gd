class_name Signals
extends RefCounted
## Traffic light timing. The same formula runs in signal.gdshader.

enum {GREEN, YELLOW, RED, ARROW}
const YEL := 3.0
const CLEAR := 2.5
static var time := 0.0
static var graph: RoadGraph


## Own offset, green, right-turn arrow time and cycle of one approach group.
static func plan(j: int, group: int) -> Vector4:
	var big := graph.ji[j * 2 + 1] == 1
	var r := absi(hash(j * 7919 + 13))
	var g0 := (36.0 + r % 12) if big else (24.0 + r % 8)
	var g1 := (25.0 + (r >> 5) % 8) if big else (17.0 + (r >> 5) % 6)
	var a := 7.0 if big else 0.0
	var one := YEL + a + CLEAR
	var off := float((r >> 9) % 70)
	if group == 0:
		return Vector4(off, g0, a, g0 + g1 + one * 2.0)
	return Vector4(off + g0 + one, g1, a, g0 + g1 + one * 2.0)


static func state(j: int, group: int) -> int:
	var p := plan(j, group)
	var t := fposmod(time - p.x, p.w)
	if t < p.y: return GREEN
	if t < p.y + YEL: return YELLOW
	if t < p.y + YEL + p.z: return ARROW
	return RED


## Seconds until this group turns green (0 while green).
static func wait(j: int, group: int) -> float:
	var p := plan(j, group)
	var t := fposmod(time - p.x, p.w)
	return 0.0 if t < p.y else p.w - t


## Seconds of green left (0 when not green).
static func remain(j: int, group: int) -> float:
	var p := plan(j, group)
	return maxf(p.y - fposmod(time - p.x, p.w), 0.0)


## Pedestrians walk together with the vehicle group of the same direction.
static func can_walk(j: int, group: int) -> bool:
	var p := plan(j, group)
	return fposmod(time - p.x, p.w) < p.y - 9.0
