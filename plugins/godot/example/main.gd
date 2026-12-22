extends Node2D
## Example: native OpenToonzPlayer (GDExtension) playing the sample xsheet.
## Copy addons/opentoonz/ (with built bin/) into a Godot 4.2+ project,
## put sample_xsheet.json at res://sample_xsheet.json, run this scene.

@onready var player: OpenToonzPlayer = $OpenToonzPlayer


func _ready() -> void:
	player.frame_changed.connect(_on_frame_changed)
	player.finished.connect(func() -> void: print("finished"))
	player.looped.connect(func() -> void: print("looped"))
	if player.load_xsheet("res://sample_xsheet.json"):
		player.play()


func _on_frame_changed(frame: int) -> void:
	for cell in player.active_cells(frame):
		print(frame, " ", cell.column, " -> ", cell.label)
