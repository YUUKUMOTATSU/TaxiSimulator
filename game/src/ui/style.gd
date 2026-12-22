class_name Style
extends RefCounted
## Colours, fonts and small building blocks of the interface.

const BG := Color(0.035, 0.042, 0.058, 0.86)
const PANEL := Color(0.055, 0.065, 0.088, 0.94)
const LINE := Color(1, 1, 1, 0.09)
const TEXT := Color(0.94, 0.95, 0.97)
const DIM := Color(0.62, 0.66, 0.72)
const GOLD := Color(0.98, 0.76, 0.22)
const GREEN := Color(0.30, 0.82, 0.48)
const RED := Color(0.96, 0.32, 0.28)
const BLUE := Color(0.28, 0.60, 1.0)
const STATE := [Color(1.0, 0.25, 0.16), Color(0.20, 0.85, 0.36), Color(0.25, 0.55, 1.0), Color(0.6, 0.62, 0.68), Color(1.0, 0.68, 0.12), Color(0.68, 0.42, 1.0)]
static var _f := {}
static var _theme: Theme


static func font(bold := false) -> Font:
	var k := Settings.lang + str(bold)
	if not _f.has(k):
		var v := FontVariation.new()
		var jp: Font = load("res://assets/fonts/NotoSansJP_700Bold.ttf")
		var sc: Font = load("res://assets/fonts/NotoSansSC_%s.ttf" % ("700Bold" if bold else "500Medium"))
		v.base_font = jp if Settings.lang == "ja" and bold else sc
		v.fallbacks = [jp, sc]
		_f[k] = v
	return _f[k]


# The fonts are held here: one that is dropped after each draw call would lose its glyph atlas.
static var _digits: Font
static var _jp: Font


static func digits() -> Font:
	if _digits == null:
		_digits = load("res://assets/fonts/DSEG7Classic-Bold.ttf")
	return _digits


static func jp() -> Font:
	if _jp == null:
		_jp = load("res://assets/fonts/NotoSansJP_700Bold.ttf")
	return _jp


static func box(c := PANEL, r := 10, border := LINE, pad := 14, w := 1) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = c
	s.set_corner_radius_all(r)
	s.border_color = border
	s.set_border_width_all(w)
	s.set_content_margin_all(pad)
	s.anti_aliasing_size = 0.8
	return s


static func theme() -> Theme:
	var t := Theme.new()
	t.default_font = font()
	t.default_font_size = 20
	t.set_color("font_color", "Label", TEXT)
	for st: Array in [["normal", Color(1, 1, 1, 0.06), LINE], ["hover", Color(1, 1, 1, 0.13), Color(1, 1, 1, 0.25)], ["pressed", Color(GOLD, 0.28), GOLD],
			["focus", Color(0, 0, 0, 0), GOLD], ["disabled", Color(1, 1, 1, 0.025), Color(1, 1, 1, 0.04)]]:
		var b := box(st[1], 8, st[2], 12, 2 if st[0] == "focus" else 1)
		b.content_margin_left = 20
		b.content_margin_right = 20
		for c in ["Button", "OptionButton", "CheckButton"]:
			t.set_stylebox(st[0], c, b)
	for c in ["Button", "OptionButton", "CheckButton"]:
		t.set_color("font_color", c, TEXT)
		t.set_color("font_hover_color", c, Color.WHITE)
		t.set_color("font_disabled_color", c, Color(1, 1, 1, 0.28))
		t.set_color("font_pressed_color", c, GOLD)
	t.set_stylebox("panel", "PanelContainer", box())
	t.set_stylebox("panel", "PopupMenu", box(Color(0.06, 0.07, 0.095, 1.0), 8, LINE, 8))
	var tab := box(Color(1, 1, 1, 0.0), 0, Color(0, 0, 0, 0), 14)
	var on := box(Color(1, 1, 1, 0.05), 0, GOLD, 14, 0)
	on.border_width_bottom = 3
	t.set_stylebox("tab_unselected", "TabContainer", tab)
	t.set_stylebox("tab_hovered", "TabContainer", box(Color(1, 1, 1, 0.05), 0, Color(0, 0, 0, 0), 14))
	t.set_stylebox("tab_selected", "TabContainer", on)
	t.set_stylebox("tab_focus", "TabContainer", box(Color(0, 0, 0, 0), 4, GOLD, 14, 2))
	t.set_stylebox("panel", "TabContainer", box(Color(0, 0, 0, 0), 0, Color(0, 0, 0, 0), 18))
	t.set_color("font_unselected_color", "TabContainer", DIM)
	t.set_color("font_selected_color", "TabContainer", Color.WHITE)
	t.set_font_size("font_size", "TabContainer", 22)
	var g := box(GOLD, 4, Color(0, 0, 0, 0), 0, 0)
	var bk := box(Color(1, 1, 1, 0.12), 4, Color(0, 0, 0, 0), 0, 0)
	for m in [g, bk]:
		m.content_margin_top = 4
		m.content_margin_bottom = 4
	t.set_stylebox("slider", "HSlider", bk)
	t.set_stylebox("grabber_area", "HSlider", g)
	t.set_stylebox("grabber_area_highlight", "HSlider", g)
	t.set_stylebox("background", "ProgressBar", bk)
	t.set_stylebox("fill", "ProgressBar", g)
	t.set_stylebox("normal", "LineEdit", box(Color(0, 0, 0, 0.35), 8, LINE, 12))
	t.set_stylebox("focus", "LineEdit", box(Color(0, 0, 0, 0.35), 8, GOLD, 12, 2))
	t.set_constant("separation", "VBoxContainer", 10)
	t.set_constant("separation", "HBoxContainer", 12)
	return t


static func label(text := "", size := 20, color := TEXT, bold := false) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	if bold:
		l.add_theme_font_override("font", font(true))
	return l


static func button(text: String, f: Callable, size := 22) -> Button:
	var b := Button.new()
	b.text = text
	b.add_theme_font_size_override("font_size", size)
	b.pressed.connect(func() -> void:
		Audio.play("tick", -10.0)
		f.call())
	return b


static func yen(n: Variant) -> String:
	return "¥" + Shift.comma(n) if int(n) >= 0 else "-¥" + Shift.comma(-int(n))


static func km(m: float) -> String:
	return "%d m" % (int(m / 10.0) * 10) if m < 1000.0 else "%.1f km" % (m / 1000.0)


static func clock(h: float) -> String:
	var m := int(h * 60.0)
	return "%02d:%02d" % [(m / 60) % 24, m % 60]


static func stars(v: float) -> String:
	var n := int(roundf(v))
	return "★".repeat(n) + "☆".repeat(5 - n)
