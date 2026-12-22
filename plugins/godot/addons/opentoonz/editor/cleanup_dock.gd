@tool
class_name ToonzCleanupDock
extends VBoxContainer
## OpenToonz Cleanup room dock: threshold, despeckle, line thickness and
## contrast parameters driving shaders/cleanup.gdshader on a preview
## texture, with JSON preset save/load. Production cleanup of .pli
## levels runs in OpenToonz; this tunes/previews the same parameters.

signal params_changed(params: Dictionary)

var params := {"threshold": 0.65, "softness": 0.08, "despeckle": 0.5,
        "line_thickness": 1.0, "contrast": 1.2}
var _preview: TextureRect
var _material: ShaderMaterial


func _ready() -> void:
    var title := Label.new()
    title.text = "Toonz Cleanup"
    add_child(title)
    _material = ShaderMaterial.new()
    _material.shader = load("res://addons/opentoonz/shaders/cleanup.gdshader")
    _preview = TextureRect.new()
    _preview.custom_minimum_size = Vector2(220, 160)
    _preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
    _preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
    _preview.material = _material
    add_child(_preview)
    _btn("Load scan/drawing…", _on_load_texture)
    _slider("Threshold", "threshold", 0.0, 1.0)
    _slider("Softness", "softness", 0.001, 0.5)
    _slider("Despeckle", "despeckle", 0.0, 1.0)
    _slider("Line thickness", "line_thickness", 0.0, 3.0)
    _slider("Contrast", "contrast", 0.0, 3.0)
    var row := HBoxContainer.new()
    add_child(row)
    var save_b := Button.new()
    save_b.text = "Save preset"
    save_b.pressed.connect(func(): _preset_dialog(true))
    row.add_child(save_b)
    var load_b := Button.new()
    load_b.text = "Load preset"
    load_b.pressed.connect(func(): _preset_dialog(false))
    row.add_child(load_b)
    _apply()


func _btn(text: String, fn: Callable) -> void:
    var b := Button.new()
    b.text = text
    b.pressed.connect(fn)
    add_child(b)


func _slider(label_text: String, key: String, min_v: float, max_v: float) -> void:
    var row := HBoxContainer.new()
    var label := Label.new()
    label.text = label_text
    label.custom_minimum_size.x = 110
    row.add_child(label)
    var slider := HSlider.new()
    slider.min_value = min_v
    slider.max_value = max_v
    slider.step = (max_v - min_v) / 200.0
    slider.value = float(params[key])
    slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
    slider.value_changed.connect(func(v):
        params[key] = v
        _apply())
    row.add_child(slider)
    add_child(row)


func _apply() -> void:
    for key in params:
        _material.set_shader_parameter(key, params[key])
    params_changed.emit(params.duplicate())


func _on_load_texture() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
    dlg.filters = PackedStringArray(["*.png, *.jpg, *.webp ; Drawing"])
    dlg.file_selected.connect(func(path):
        var img := Image.load_from_file(path)
        if img != null:
            var tex := ImageTexture.create_from_image(img)
            _preview.texture = tex
            _material.set_shader_parameter("source_texture", tex))
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


func _preset_dialog(save: bool) -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_SAVE_FILE if save \
            else EditorFileDialog.FILE_MODE_OPEN_FILE
    dlg.filters = PackedStringArray(["*.json ; Cleanup preset"])
    dlg.file_selected.connect(func(path):
        if save:
            var f := FileAccess.open(path, FileAccess.WRITE)
            if f != null:
                f.store_string(JSON.stringify(params, "\t"))
        elif FileAccess.file_exists(path):
            var parsed: Variant = JSON.parse_string(
                    FileAccess.get_file_as_string(path))
            if typeof(parsed) == TYPE_DICTIONARY:
                for key in params:
                    if parsed.has(key):
                        params[key] = float(parsed[key])
                _apply())
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)
