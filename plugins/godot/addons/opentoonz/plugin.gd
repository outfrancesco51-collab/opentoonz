@tool
extends EditorPlugin
## OpenToonz addon entry point (Godot 4).
##
## Registers the GDScript node types so they appear in the editor's
## "Create New Node" dialog. The optional GDExtension classes
## (OpenToonzPlayerNative / OpenToonzCanvasNative, see ../../gdextension)
## register themselves through ClassDB when the native library is loaded;
## they are NOT required for this addon to work.

const PlayerScript := preload("res://addons/opentoonz/opentoonz_player.gd")
const CanvasScript := preload("res://addons/opentoonz/opentoonz_canvas.gd")


func _enter_tree() -> void:
	add_custom_type("OpenToonzPlayer", "Node2D", PlayerScript, null)
	add_custom_type("OpenToonzCanvas", "Node2D", CanvasScript, null)


func _exit_tree() -> void:
	remove_custom_type("OpenToonzPlayer")
	remove_custom_type("OpenToonzCanvas")
