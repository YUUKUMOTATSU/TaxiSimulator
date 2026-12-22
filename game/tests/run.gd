extends Node
## godot --headless --path game --fixed-fps 120 res://tests/run.tscn -- <test> [args]
## "check" compiles every script; other names run tests/<name>.gd.

func _ready() -> void:
	var a := OS.get_cmdline_user_args()
	var code := 0
	if a.is_empty() or a[0] == "check":
		code = _check("res://src") + _check("res://tests")
		print("check: ", "ok" if code == 0 else "%d broken" % code)
	else:
		var s: GDScript = load("res://tests/%s.gd" % a[0])
		if s == null or not s.can_instantiate():
			code = 1
		else:
			var n: Node = s.new()
			add_child(n)
			code = await n.run(a.slice(1))
	get_tree().quit(code)


func _check(dir: String) -> int:
	var bad := 0
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			var s: GDScript = load(dir + "/" + f)
			if s == null or not s.can_instantiate():
				print("BROKEN ", dir, "/", f)
				bad += 1
	for d in DirAccess.get_directories_at(dir):
		bad += _check(dir + "/" + d)
	return bad
