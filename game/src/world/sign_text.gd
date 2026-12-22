class_name SignText
extends RefCounted
## Batches every shop sign of a tile into one board mesh and one mesh per glyph
## page, instead of a Label3D (and a draw call) each.

const EM := 64
const TURN := "ー〜～-−—–‐()（）「」・…"
## board colour, text colour
const PALETTE: Array[Array] = [
	[Color(0.80, 0.80, 0.78), Color(0.03, 0.03, 0.04)], [Color(0.62, 0.03, 0.03), Color(0.95, 0.95, 0.92)],
	[Color(0.03, 0.09, 0.36), Color(0.95, 0.95, 0.95)], [Color(0.85, 0.62, 0.03), Color(0.35, 0.02, 0.02)],
	[Color(0.03, 0.27, 0.12), Color(0.95, 0.95, 0.90)], [Color(0.82, 0.82, 0.80), Color(0.62, 0.03, 0.03)],
	[Color(0.03, 0.03, 0.035), Color(0.92, 0.88, 0.75)], [Color(0.80, 0.80, 0.80), Color(0.02, 0.15, 0.50)],
	[Color(0.55, 0.16, 0.02), Color(0.98, 0.95, 0.85)], [Color(0.86, 0.85, 0.80), Color(0.05, 0.30, 0.12)],
	[Color(0.20, 0.10, 0.05), Color(0.93, 0.86, 0.68)], [Color(0.76, 0.10, 0.30), Color(0.98, 0.95, 0.95)],
	[Color(0.05, 0.36, 0.52), Color(0.97, 0.98, 0.98)], [Color(0.85, 0.80, 0.62), Color(0.25, 0.10, 0.04)],
	[Color(0.10, 0.10, 0.11), Color(0.96, 0.75, 0.10)], [Color(0.84, 0.84, 0.82), Color(0.42, 0.05, 0.36)]]

static var _font: FontFile
static var _rid: RID
static var _pages := {}
static var _lock := Mutex.new()


static func setup() -> void:
	if _font:
		return
	_font = load("res://assets/fonts/NotoSansJP_700Bold.ttf")
	_font.generate_mipmaps = true
	_rid = _font.get_rids()[0]


static func build(d: Dictionary) -> Node3D:
	if not d.has("sign"):
		return null
	var ts := TextServerManager.get_primary_interface()
	var a: PackedFloat32Array = d.sign
	var texts := (d.sign_t as PackedByteArray).get_string_from_utf8().split("\n")
	var kit := MeshKit.new()
	var pages := {}
	var size := Vector2i(EM, 0)
	_lock.lock()
	for i in texts.size():
		var o := i * 8
		var c := Vector3(a[o], a[o + 1], a[o + 2])
		var n := Vector3(cos(a[o + 3]), 0, sin(a[o + 3]))
		var w := a[o + 4]
		var h := a[o + 5]
		var blade := a[o + 6] > 0.5
		var pal: Array = PALETTE[int(a[o + 7]) & 15]
		var glow := 0.75 if blade or i % 3 else 0.35
		var bg: Color = pal[0]
		bg.a = glow
		var fg: Color = pal[1]
		fg.a = 1.0
		var bs := Basis(Vector3.UP, -a[o + 3])
		var frame := Color(0.12, 0.12, 0.13, 0.0)
		var th := 0.13 if blade else 0.09
		kit.box(c, Vector3(th, h * 0.5 + 0.04, w * 0.5 + 0.04), frame, bs)
		for s: float in ([1.0, -1.0] if blade else [1.0]):
			var f := n * s
			var r := Vector3(f.z, 0, -f.x)
			var u := Vector3.UP
			var q := c + f * (th + 0.006)
			kit.quad(q - r * w * 0.5 + u * h * 0.5, q + r * w * 0.5 + u * h * 0.5, q + r * w * 0.5 - u * h * 0.5, q - r * w * 0.5 - u * h * 0.5, bg)
			_text(ts, texts[i], q + f * 0.008, r, u, f, w, h, blade, fg, pages, size)
	var root := Node3D.new()
	var m := kit.commit(Mats.board)
	root.add_child(TileBuilder._mesh_node(m, "boards"))
	for p: int in pages:
		var k: MeshKit = pages[p][0]
		var rid := ts.font_get_glyph_texture_rid(_rid, size, pages[p][1])
		if not _pages.has(p):
			_pages[p] = Mats.shader("glyph")
		(_pages[p] as ShaderMaterial).set_shader_parameter("tex", rid)
		var node := TileBuilder._mesh_node(k.commit(_pages[p]), "glyphs", false)
		node.visibility_range_end = 260.0
		root.add_child(node)
	_lock.unlock()
	return root


static func _text(ts: TextServer, t: String, c: Vector3, r: Vector3, u: Vector3, n: Vector3, w: float, h: float, vert: bool, col: Color, pages: Dictionary, size: Vector2i) -> void:
	var gl := PackedInt32Array()
	var adv := PackedFloat32Array()
	var total := 0.0
	for ch in t:
		var g := ts.font_get_glyph_index(_rid, EM, ch.unicode_at(0), 0)
		gl.append(g)
		var ad := ts.font_get_glyph_advance(_rid, EM, g).x
		adv.append(ad)
		total += ad
	var s: float
	var pen := 0.0
	if vert:
		s = minf(w * 0.80 / EM, h * 0.94 / (EM * 1.02 * t.length()))
		pen = -0.5 * EM * 1.02 * t.length()
	else:
		s = minf(h * 0.74 / EM, w * 0.92 / maxf(total, 1.0))
		pen = -0.5 * total
	for i in gl.size():
		var g := gl[i]
		var uv := ts.font_get_glyph_uv_rect(_rid, size, g)
		var gs := ts.font_get_glyph_size(_rid, size, g)
		var off := ts.font_get_glyph_offset(_rid, size, g)
		if gs.x > 0.0 and gs.y > 0.0:
			var page := ts.font_get_glyph_texture_idx(_rid, size, g)
			if page >= 0:
				if not pages.has(page):
					pages[page] = [MeshKit.new(), g]
				var tsz := ts.font_get_glyph_texture_size(_rid, size, g)
				var x0: float
				var y0: float
				var rot := false
				if vert:
					rot = TURN.contains(t[i])
					x0 = -gs.x * 0.5
					y0 = off.y + EM * 0.38 if not rot else -gs.y * 0.5
				else:
					x0 = pen + off.x
					y0 = off.y + EM * 0.36
				var cs: Array[Vector2] = [Vector2(x0, y0), Vector2(x0 + gs.x, y0), Vector2(x0 + gs.x, y0 + gs.y), Vector2(x0, y0 + gs.y)]
				var cy := pen + EM * 0.51 if vert else 0.0
				var p: Array[Vector3] = []
				for q in cs:
					if rot:
						q = Vector2(-q.y, q.x)
					p.append(c + r * q.x * s - u * (q.y + cy) * s)
				(pages[page][0] as MeshKit).quad(p[0], p[1], p[2], p[3], col, Rect2(uv.position / tsz, uv.size / tsz))
		pen += EM * 1.02 if vert else adv[i]
