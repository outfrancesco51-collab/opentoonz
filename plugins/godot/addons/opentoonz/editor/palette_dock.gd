@tool
class_name ToonzPaletteDock
extends VBoxContainer
## OpenToonz Palette room dock: style swatches with index/name, color
## picker editing, add/remove styles, import/export JSON and .gpl.
## Emits style_selected so Ink & Paint can paint with the chosen style.

signal style_selected(index: int, color: Color)

var palette: ToonzPalette
var selected_index: int = 1
var _grid: GridContainer
var _picker: ColorPickerButton
var _name_edit: LineEdit


func _ready() -> void:
    palette = ToonzPalette.new()
    var title := Label.new()
    title.text = "Toonz Palette"
    add_child(title)
    var scroll := ScrollContainer.new()
    scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
    add_child(scroll)
    _grid = GridContainer.new()
    _grid.columns = 4
    scroll.add_child(_grid)
    _name_edit = LineEdit.new()
    _name_edit.placeholder_text = "Style name"
    add_child(_name_edit)
    _picker = ColorPickerButton.new()
    _picker.color_changed.connect(_on_color_changed)
    add_child(_picker)
    var row := HBoxContainer.new()
    add_child(row)
    _btn(row, "Add style", func():
        selected_index = palette.add_style(
                _name_edit.text if not _name_edit.text.is_empty() else "Style",
                _picker.color)
        _rebuild())
    _btn(row, "Remove", func():
        palette.remove_style(selected_index)
        _rebuild())
    var row2 := HBoxContainer.new()
    add_child(row2)
    _btn(row2, "Import", _on_import)
    _btn(row2, "Export JSON", func(): _on_export(false))
    _btn(row2, "Export .gpl", func(): _on_export(true))
    _rebuild()


func _btn(parent: Container, text: String, fn: Callable) -> void:
    var b := Button.new()
    b.text = text
    b.pressed.connect(fn)
    parent.add_child(b)


func _rebuild() -> void:
    for child in _grid.get_children():
        _grid.remove_child(child)
        child.queue_free()
    for s in palette.styles:
        var idx := int(s["index"])
        var b := Button.new()
        b.custom_minimum_size = Vector2(52, 44)
        b.text = "%d\n%s" % [idx, String(s["name"]).left(8)]
        b.tooltip_text = "%d: %s" % [idx, s["name"]]
        var sb := StyleBoxFlat.new()
        sb.bg_color = s["color"]
        sb.border_color = Color(1, 0.85, 0.25) if idx == selected_index \
                else Color(0.3, 0.3, 0.3)
        sb.set_border_width_all(3 if idx == selected_index else 1)
        b.add_theme_stylebox_override("normal", sb)
        b.pressed.connect(func(): select_style(idx))
        _grid.add_child(b)


func select_style(index: int) -> void:
    selected_index = index
    _picker.color = palette.color_of(index)
    for s in palette.styles:
        if int(s["index"]) == index:
            _name_edit.text = String(s["name"])
    style_selected.emit(index, palette.color_of(index))
    _rebuild()


func _on_color_changed(color: Color) -> void:
    palette.set_style(selected_index,
            _name_edit.text if not _name_edit.text.is_empty() else "Style", color)
    style_selected.emit(selected_index, color)
    _rebuild()


func _on_import() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
    dlg.filters = PackedStringArray(["*.json, *.gpl ; Palette"])
    dlg.file_selected.connect(func(path):
        var ok: bool = palette.load_gpl(path) if path.ends_with(".gpl") \
                else palette.load_json(path)
        if ok:
            _rebuild())
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


func _on_export(as_gpl: bool) -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_SAVE_FILE
    dlg.filters = PackedStringArray(
            ["*.gpl ; GIMP palette"] if as_gpl else ["*.json ; Palette JSON"])
    dlg.file_selected.connect(func(path):
        if as_gpl:
            palette.save_gpl(path)
        else:
            palette.save_json(path))
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)
