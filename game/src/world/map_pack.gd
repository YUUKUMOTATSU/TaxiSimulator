class_name MapPack
extends RefCounted
## Reader for the .txpk containers written by tools/mapgen/pack.py.
## Safe to call from worker threads.

const DIR := "res://data/maps/"
const VEC3: Array[String] = ["road_v", "walk_v", "land_v", "grass_v", "dirt_v", "ballast_v", "water_v", "white_v", "yellow_v", "pt", "node"]

var meta := {}
var _file: FileAccess
var _base := 0
var _index := {}
var _lock := Mutex.new()


static func open(region: String) -> MapPack:
	var f := FileAccess.open(DIR + region + ".txpk", FileAccess.READ)
	if f == null or f.get_buffer(4).get_string_from_ascii() != "TXPK":
		push_error("Map not found or damaged: " + region)
		return null
	var p := MapPack.new()
	var n := f.get_32()
	p.meta = JSON.parse_string(f.get_buffer(n).get_string_from_utf8())
	p._index = p.meta.index
	p.meta.erase("index")
	p._base = 8 + n
	p._file = f
	return p


static func available() -> PackedStringArray:
	var out := PackedStringArray()
	for r in ["tokyo", "chiba"]:
		if FileAccess.file_exists(DIR + r + ".txpk"):
			out.append(r)
	return out


func has(key: String) -> bool:
	return _index.has(key)


## Arrays of one block: "f" PackedFloat32Array, "i" PackedInt32Array, "b" PackedByteArray.
func block(key: String) -> Dictionary:
	if not _index.has(key):
		return {}
	var e: Array = _index[key]
	_lock.lock()
	_file.seek(_base + int(e[0]))
	var raw := _file.get_buffer(int(e[1]))
	_lock.unlock()
	raw = raw.decompress(int(e[2]), FileAccess.COMPRESSION_ZSTD)
	var hn := raw.decode_u32(0)
	var head: Array = JSON.parse_string(raw.slice(4, 4 + hn).get_string_from_utf8())
	var o := 4 + hn
	var out := {}
	for h: Array in head:
		var n := int(h[2])
		match h[1]:
			"f":
				var b := raw.slice(o, o + n * 4)
				if key == "mapbg":
					out[h[0]] = b.to_vector2_array()
				elif h[0] in VEC3:
					out[h[0]] = b.to_vector3_array()
				else:
					out[h[0]] = b.to_float32_array()
				o += n * 4
			"i":
				out[h[0]] = raw.slice(o, o + n * 4).to_int32_array()
				o += n * 4
			_:
				out[h[0]] = raw.slice(o, o + n)
				o += n + (-n & 3)
	return out


