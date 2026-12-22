@tool
class_name ToonzXSheetDock
extends VBoxContainer
## "Toonz-XSheet" bottom panel, under Godot's animation area: the
## OpenToonz xsheet inside the Godot editor. Open/save xsheet JSON
## (schema v1), playhead scrub synced with the edited scene's
## OpenToonzPlayer when present, 1's/2's/3's/4's exposure buttons,
## insert/delete frame, onion-skin toggle + range. Edits timing only.

const GridScript := preload("res://addons/opentoonz/editor/xsheet_grid.gd")

var document: ToonzXSheetDocument
var grid: ToonzXSheetGrid
var _status: Label
var _onion_toggle: CheckBox
var _onion_prev: SpinBox
var _onion_next: SpinBox
var _playing := false
var _accumulator := 0.0


func _ready() -> void:
    document = ToonzXSheetDocument.new()
    var toolbar := HBoxContainer.new()
    add_child(toolbar)
    _add_button(toolbar, "Open JSON", _on_open)
    _add_button(toolbar, "Save JSON", _on_save)
    _add_button(toolbar, "▶ Play", _on_play_toggle)
    toolbar.add_child(VSeparator.new())
    for step in [1, 2, 3, 4]:
        var b := Button.new()
        b.text = str(step) + "'s"
        b.tooltip_text = "Re-time selection on %d's (each drawing held %d frames)" % [step, step]
        b.pressed.connect(_on_step.bind(step))
        toolbar.add_child(b)
    toolbar.add_child(VSeparator.new())
    _add_button(toolbar, "Insert Frame", func(): document.insert_frames(grid.playhead_frame))
    _add_button(toolbar, "Delete Frame", func(): document.delete_frames(grid.playhead_frame))
    toolbar.add_child(VSeparator.new())
    _onion_toggle = CheckBox.new()
    _onion_toggle.text = "Onion Skin"
    _onion_toggle.toggled.connect(_on_onion_changed)
    toolbar.add_child(_onion_toggle)
    _onion_prev = _add_spin(toolbar, "Prev", 1, 0, 10)
    _onion_next = _add_spin(toolbar, "Next", 1, 0, 10)
    _status = Label.new()
    _status.text = "Toonz-XSheet: open an xsheet JSON (tools/godot_export.py output)"
    add_child(_status)
    var scroll := ScrollContainer.new()
    scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
    add_child(scroll)
    grid = GridScript.new()
    grid.set_document(document)
    grid.frame_scrubbed.connect(_on_frame_scrubbed)
    grid.cell_edit_requested.connect(_on_cell_edit)
    scroll.add_child(grid)
    set_process(true)


func _process(delta: float) -> void:
    if not _playing or document.frame_count <= 0:
        return
    _accumulator += delta
    var step_time := 1.0 / maxf(1.0, document.fps)
    while _accumulator >= step_time:
        _accumulator -= step_time
        var next := grid.playhead_frame + 1
        if next >= document.frame_count:
            next = 0
        grid.set_playhead(next)
        _sync_player(next)


func _add_button(parent: Container, text: String, fn: Callable) -> Button:
    var b := Button.new()
    b.text = text
    b.pressed.connect(fn)
    parent.add_child(b)
    return b


func _add_spin(parent: Container, label: String, value: int,
        min_v: int, max_v: int) -> SpinBox:
    var l := Label.new()
    l.text = label
    parent.add_child(l)
    var s := SpinBox.new()
    s.min_value = min_v
    s.max_value = max_v
    s.value = value
    s.value_changed.connect(func(_v): _on_onion_changed(_onion_toggle.button_pressed))
    parent.add_child(s)
    return s


func load_path(path: String) -> void:
    if document.load_file(path):
        grid.set_document(document)
        grid.set_playhead(0)
        _status.text = "%s — %d frames @ %g fps, %d columns" % [
                path.get_file(), document.frame_count, document.fps,
                document.columns.size()]
    else:
        _status.text = "Could not load " + path


func _on_open() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
    dlg.filters = PackedStringArray(["*.json ; Xsheet JSON"])
    dlg.file_selected.connect(load_path)
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


func _on_save() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_SAVE_FILE
    dlg.filters = PackedStringArray(["*.json ; Xsheet JSON"])
    dlg.file_selected.connect(func(path):
        _status.text = "Saved " + path if document.save_file(path) else "Save failed")
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


func _on_play_toggle() -> void:
    _playing = not _playing


func _on_step(step: int) -> void:
    var from_f := mini(grid.sel_from, grid.sel_to)
    var to_f := maxi(grid.sel_from, grid.sel_to)
    if from_f == to_f:
        from_f = 0
        to_f = document.frame_count - 1
    var placed := document.apply_step(grid.sel_column, step, from_f, to_f)
    _status.text = "On " + str(step) + "'s: %d drawings re-timed in column %d" % [
            step, placed, grid.sel_column + 1]
    grid.queue_redraw()


func _on_onion_changed(enabled: bool) -> void:
    grid.onion_enabled = enabled
    grid.onion_prev = int(_onion_prev.value)
    grid.onion_next = int(_onion_next.value)
    grid.queue_redraw()


func _on_frame_scrubbed(frame: int) -> void:
    _sync_player(frame)
    var active := document.active_cells(frame)
    var names: Array[String] = []
    for a in active:
        names.append("%s=%s" % [a["name"], a["label"]])
    _status.text = "Frame %d/%d  %s" % [frame + 1, document.frame_count,
            "  ".join(names)]


func _on_cell_edit(column: int, frame: int) -> void:
    var dlg := AcceptDialog.new()
    dlg.title = "Cell label (empty clears)"
    var edit := LineEdit.new()
    var cell := document.cell_at(column, frame)
    edit.text = String(cell.get("label", ""))
    dlg.add_child(edit)
    dlg.confirmed.connect(func():
        document.set_cell(column, frame, edit.text.strip_edges(),
                int(cell.get("length", 1)) if not cell.is_empty() else 1)
        grid.queue_redraw())
    add_child(dlg)
    dlg.popup_centered()


## Scrub the edited scene's OpenToonzPlayer (native or GDScript) if any.
func _sync_player(frame: int) -> void:
    if not Engine.is_editor_hint():
        return
    var root := EditorInterface.get_edited_scene_root()
    if root == null:
        return
    var player := _find_player(root)
    if player != null and player.has_method("seek"):
        player.call("seek", frame)


func _find_player(node: Node) -> Node:
    if node.get_class() == "OpenToonzPlayer" \
            or node.name.begins_with("OpenToonzPlayer"):
        return node
    for child in node.get_children():
        var found := _find_player(child)
        if found != null:
            return found
    return null
