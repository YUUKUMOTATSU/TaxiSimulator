class_name PauseMenu
extends Screen
signal go(what: String)


func _ready() -> void:
	backdrop("", 0.62)
	var p := PanelContainer.new()
	p.set_anchors_preset(PRESET_CENTER)
	p.grow_horizontal = GROW_DIRECTION_BOTH
	p.grow_vertical = GROW_DIRECTION_BOTH
	p.add_theme_stylebox_override("panel", Style.box(Style.PANEL, 16, Style.LINE, 34))
	var v := VBoxContainer.new()
	v.custom_minimum_size.x = 420
	v.add_child(Style.label(Settings.t("暂停", "一時停止"), 32, Style.TEXT, true))
	for q: Array in [["resume", Settings.t("继续驾驶", "運転に戻る")], ["map", Settings.t("地图", "地図")], ["settings", Settings.t("设置", "設定")],
			["tow", Settings.t("呼叫道路救援 ¥13,000", "ロードサービス ¥13,000")], ["end", Settings.t("直接收车结算", "帰庫して乗務を終える")]]:
		v.add_child(Style.button(q[1], func() -> void: go.emit(q[0]), 24))
	p.add_child(v)
	add_child(p)
	focus_first.call_deferred(p)


func _input(e: InputEvent) -> void:
	if e.is_action_pressed("pause") or e.is_action_pressed("ui_cancel"):
		if visible:
			get_viewport().set_input_as_handled()
			go.emit("resume")
