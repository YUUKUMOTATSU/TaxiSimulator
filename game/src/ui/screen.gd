class_name Screen
extends Control
## Base of the menu pages: backdrop, title and keyboard or pad focus.

var body := VBoxContainer.new()


func _init() -> void:
	theme = Style.theme()
	set_anchors_preset(PRESET_FULL_RECT)
	process_mode = Node.PROCESS_MODE_ALWAYS


func backdrop(img := "", dim := 0.45) -> void:
	if img:
		var t := TextureRect.new()
		t.texture = load(img)
		t.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		t.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
		t.set_anchors_preset(PRESET_FULL_RECT)
		add_child(t)
	var c := ColorRect.new()
	c.color = Color(0.015, 0.02, 0.035, dim)
	c.set_anchors_preset(PRESET_FULL_RECT)
	add_child(c)


func column(x: float, y: float, w: float, anchor := PRESET_TOP_LEFT) -> VBoxContainer:
	var v := VBoxContainer.new()
	Hud._place(v, anchor, Vector2(x, y), Vector2(w, 0))
	add_child(v)
	return v


static func focus_first(n: Node) -> void:
	for c in n.find_children("*", "BaseButton", true, false):
		if c.visible and not c.disabled and (c as Control).is_visible_in_tree():
			c.grab_focus.call_deferred()
			return


static func spacer(h := 12.0) -> Control:
	var c := Control.new()
	c.custom_minimum_size.y = h
	return c


static func ask(parent: Node, text: String, yes: Callable) -> void:
	var s := Screen.new()
	s.backdrop("", 0.7)
	var p := PanelContainer.new()
	p.set_anchors_preset(PRESET_CENTER)
	p.grow_horizontal = GROW_DIRECTION_BOTH
	p.grow_vertical = GROW_DIRECTION_BOTH
	p.add_theme_stylebox_override("panel", Style.box(Style.PANEL, 14, Style.LINE, 30))
	var v := VBoxContainer.new()
	var l := Style.label(text, 23)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size.x = 560
	v.add_child(l)
	v.add_child(spacer())
	var h := HBoxContainer.new()
	h.alignment = BoxContainer.ALIGNMENT_END
	h.add_child(Style.button(Settings.t("取消", "キャンセル"), s.queue_free))
	h.add_child(Style.button(Settings.t("确定", "OK"), func() -> void:
		s.queue_free()
		yes.call()))
	v.add_child(h)
	p.add_child(v)
	s.add_child(p)
	parent.add_child(s)
	focus_first(h)
