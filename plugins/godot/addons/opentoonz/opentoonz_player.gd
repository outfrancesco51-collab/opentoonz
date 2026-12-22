class_name OpenToonzPlayerScript
extends Node2D
## Plays back OpenToonz xsheet timing data exported as JSON (schema v1).
##
## This node does NOT render OpenToonz drawings. It loads the timing
## contract described in ../../README.md ("JSON xsheet schema v1"),
## advances a frame counter at [member fps], emits [signal frame_changed]
## and draws a schematic strip of the cells active at the current frame
## (one row per column). Game code can react to [signal frame_changed]
## and [method active_cells] to show its own sprites/levels in sync.
##
## Frames are 0-based: valid frames are 0 .. frame_count - 1.
## A cell covers frames start .. start + length - 1.

signal frame_changed(frame: int)
## Emitted after a successful load_xsheet() / set_xsheet_data().
signal xsheet_loaded(frame_count: int, column_count: int)

## Playback rate; overwritten by the "fps" field when data is loaded.
@export var fps: float = 24.0
## Total frames; overwritten by the "frameCount" field when data is loaded.
@export var frame_count: int = 0
## Restart from frame 0 after the last frame instead of stopping.
@export var loop: bool = true
## Optional JSON file loaded automatically in _ready() ("" = none).
@export_file("*.json") var xsheet_path: String = ""

## Height in pixels of one column row in the schematic drawing.
@export var row_height: float = 28.0
## Width in pixels of the schematic drawing.
@export var strip_width: float = 480.0

var current_frame: int = 0
var playing: bool = false

var _columns: Array = [] # Array of Dictionary, as parsed from JSON
var _accumulator: float = 0.0


func _ready() -> void:
	if not xsheet_path.is_empty():
		load_xsheet(xsheet_path)


func _process(delta: float) -> void:
	if not playing or frame_count <= 0 or fps <= 0.0:
		return
	_accumulator += delta
	var frame_duration := 1.0 / fps
	while _accumulator >= frame_duration:
		_accumulator -= frame_duration
		if current_frame + 1 >= frame_count:
			if loop:
				seek(0)
			else:
				pause()
				return
		else:
			seek(current_frame + 1)


## Load and parse a schema v1 JSON file. Returns false (and keeps the
## previous data) when the file is missing, invalid JSON, or not schema v1.
func load_xsheet(path: String) -> bool:
	if not FileAccess.file_exists(path):
		push_error("OpenToonzPlayer: xsheet file not found: %s" % path)
		return false
	var text := FileAccess.get_file_as_string(path)
	var parsed: Variant = JSON.parse_string(text)
	if typeof(parsed) != TYPE_DICTIONARY:
		push_error("OpenToonzPlayer: invalid JSON in %s" % path)
		return false
	return set_xsheet_data(parsed)


## Apply already-parsed schema v1 data. See README for the contract.
func set_xsheet_data(data: Dictionary) -> bool:
	if int(data.get("schemaVersion", 0)) != 1:
		push_error("OpenToonzPlayer: unsupported schemaVersion (expected 1)")
		return false
	var new_fps := float(data.get("fps", 0.0))
	var new_frame_count := int(data.get("frameCount", 0))
	var new_columns: Variant = data.get("columns", [])
	if new_fps <= 0.0 or new_frame_count <= 0 or typeof(new_columns) != TYPE_ARRAY:
		push_error("OpenToonzPlayer: fps/frameCount/columns missing or invalid")
		return false
	fps = new_fps
	frame_count = new_frame_count
	_columns = new_columns
	current_frame = 0
	_accumulator = 0.0
	xsheet_loaded.emit(frame_count, _columns.size())
	frame_changed.emit(current_frame)
	queue_redraw()
	return true


func play() -> void:
	if frame_count > 0:
		playing = true


func pause() -> void:
	playing = false


func stop() -> void:
	playing = false
	seek(0)


## Jump to a frame (clamped to the valid range). Emits frame_changed
## only when the frame actually changes.
func seek(frame: int) -> void:
	if frame_count <= 0:
		return
	var clamped := clampi(frame, 0, frame_count - 1)
	if clamped == current_frame:
		return
	current_frame = clamped
	frame_changed.emit(current_frame)
	queue_redraw()


## Cells active at [param frame] (default: current frame), as an Array of
## Dictionaries: {column, type, label, start, length, frame_in_cell}.
func active_cells(frame: int = -1) -> Array:
	var at := current_frame if frame < 0 else frame
	var result: Array = []
	for column: Variant in _columns:
		if typeof(column) != TYPE_DICTIONARY:
			continue
		var cells: Variant = column.get("cells", [])
		if typeof(cells) != TYPE_ARRAY:
			continue
		for cell: Variant in cells:
			if typeof(cell) != TYPE_DICTIONARY:
				continue
			var start := int(cell.get("start", 0))
			var length := int(cell.get("length", 0))
			if at >= start and at < start + length:
				result.append({
					"column": String(column.get("name", "")),
					"type": String(column.get("type", "")),
					"label": String(cell.get("label", "")),
					"start": start,
					"length": length,
					"frame_in_cell": at - start,
				})
	return result


func column_count() -> int:
	return _columns.size()


func _draw() -> void:
	# Schematic view only: one row per column, active cell highlighted.
	# This is a timing debug view, not a rendering of the drawings.
	var font := ThemeDB.fallback_font
	for row in _columns.size():
		var column: Dictionary = _columns[row]
		var y := row * row_height
		draw_rect(Rect2(0.0, y, strip_width, row_height - 2.0),
				Color(0.16, 0.16, 0.18, 0.9))
		var label := String(column.get("name", ""))
		var cells: Variant = column.get("cells", [])
		if typeof(cells) == TYPE_ARRAY:
			for cell: Variant in cells:
				if typeof(cell) != TYPE_DICTIONARY:
					continue
				var start := int(cell.get("start", 0))
				var length := int(cell.get("length", 0))
				if current_frame >= start and current_frame < start + length:
					draw_rect(Rect2(0.0, y, strip_width, row_height - 2.0),
							Color(0.20, 0.45, 0.75, 0.9))
					label += "  " + String(cell.get("label", ""))
		if font != null:
			draw_string(font, Vector2(6.0, y + row_height * 0.68), label,
					HORIZONTAL_ALIGNMENT_LEFT, -1.0, 14, Color.WHITE)
	if font != null:
		draw_string(font, Vector2(0.0, _columns.size() * row_height + 18.0),
				"frame %d / %d @ %s fps" % [current_frame, frame_count, fps],
				HORIZONTAL_ALIGNMENT_LEFT, -1.0, 14, Color(0.85, 0.85, 0.85))
