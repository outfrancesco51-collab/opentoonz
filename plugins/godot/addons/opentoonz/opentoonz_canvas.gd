class_name OpenToonzCanvasScript
extends Node2D
## Placeholder canvas node (honest stub).
##
## Drawing with OpenToonz tools inside Godot is NOT implemented yet:
## there is no brush engine, no level rendering and no stroke capture
## here. This node only draws a checkerboard + border so scenes can be
## laid out and the addon registration can be verified end to end.
## Use OpenToonzPlayer for xsheet timing playback.

## Size of the placeholder area, in pixels.
@export var canvas_size: Vector2 = Vector2(640.0, 360.0):
	set(value):
		canvas_size = value
		queue_redraw()
## Checkerboard square size, in pixels.
@export var checker_size: float = 32.0


## Always true for now: lets game/editor code detect the stub honestly
## instead of assuming real drawing support.
func is_stub() -> bool:
	return true


func _draw() -> void:
	var light := Color(0.92, 0.92, 0.92)
	var dark := Color(0.78, 0.78, 0.78)
	var cols := int(ceil(canvas_size.x / checker_size))
	var rows := int(ceil(canvas_size.y / checker_size))
	for row in rows:
		for col in cols:
			var color := light if (row + col) % 2 == 0 else dark
			draw_rect(Rect2(col * checker_size, row * checker_size,
					checker_size, checker_size), color)
	draw_rect(Rect2(Vector2.ZERO, canvas_size), Color(0.25, 0.25, 0.28),
			false, 2.0)
	var font := ThemeDB.fallback_font
	if font != null:
		draw_string(font, Vector2(8.0, 20.0),
				"OpenToonzCanvas (stub - drawing not implemented)",
				HORIZONTAL_ALIGNMENT_LEFT, -1.0, 14, Color(0.2, 0.2, 0.2))
