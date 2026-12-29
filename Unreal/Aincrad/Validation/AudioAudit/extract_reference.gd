extends SceneTree
# Only run with an isolated --path containing copies of the three Godot resources.
func _initialize() -> void:
	for part in ["hymn","stride","summit"]:
		var a = load("res://"+part+".res") as AudioStreamMP3
		if a == null:
			quit(1)
			return
		print(part, " seconds=",a.get_length()," loop=",a.loop," offset=",a.loop_offset," bytes=",a.data.size())
		var dst = FileAccess.open("res://"+part+".mp3", FileAccess.WRITE)
		dst.store_buffer(a.data)
		dst.close()
	quit()
