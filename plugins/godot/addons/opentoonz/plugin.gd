@tool
extends EditorPlugin
## OpenToonz addon entry point (Godot 4).
##
## The native GDExtension registers OpenToonzPlayer, OpenToonzXsheet and
## OpenToonzCanvas through ClassDB when bin/ + opentoonz.gdextension are
## present in this folder. The GDScript fallbacks below are registered
## under *Script names so both can coexist without a class_name clash;
## they need no native library.

const PlayerScript := preload("res://addons/opentoonz/opentoonz_player.gd")
const CanvasScript := preload("res://addons/opentoonz/opentoonz_canvas.gd")


func _enter_tree() -> void:
	add_custom_type("OpenToonzPlayerScript", "Node2D", PlayerScript, null)
	add_custom_type("OpenToonzCanvasScript", "Node2D", CanvasScript, null)


func _exit_tree() -> void:
	remove_custom_type("OpenToonzPlayerScript")
	remove_custom_type("OpenToonzCanvasScript")
