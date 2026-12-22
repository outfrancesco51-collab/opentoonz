@tool
class_name ToonzInkPaintDock
extends VBoxContainer
## OpenToonz Ink & Paint room dock: paint tool selection (Fill, Ink,
## Eraser, Picker), fill tolerance, gap close, line threshold and the
## active palette style, previewed through shaders/inkpaint_fill.gdshader.
## Real region fill on .pli levels runs in OpenToonz.

signal tool_changed(tool: String)
signal params_changed(params: Dictionary)

var tool: String = "fill"
var fill_color: Color = Color(0.98, 0.80, 0.66)
var style_index: int = 2
var params := {"tolerance": 0.25, "gap_close": 1.0, "line_threshold": 0.45}
var _preview: TextureRect
var _material: ShaderMaterial
var _style_label: Label


func _ready() -> void:
    var title := Label.new()
    title.text = "Toonz Ink & Paint"
    add_child(title)
    var tools := HBoxContainer.new()
    add_child(tools)
    var group := ButtonGroup.new()
    for t in ["fill", "ink", "eraser", "picker"]:
        var b := Button.new()
        b.text = t.capitalize()
        b.toggle_mode = true
        b.button_group = group
        b.button_pressed = t == tool
        b.pressed.connect(func():
            tool = t
            tool_changed.emit(tool))
        tools.add_child(b)
    _style_label = Label.new()
    _style_label.text = "Style 2"
    add_child(_style_label)
    var picker := ColorPickerButton.new()
    picker.color = fill_color
    picker.color_changed.connect(func(c):
        fill_color = c
        _apply())
    add_child(picker)
    _material = ShaderMaterial.new()
    _material.shader = load("res://addons/opentoonz/shaders/inkpaint_fill.gdshader")
    _preview = TextureRect.new()
    _preview.custom_minimum_size = Vector2(220, 160)
    _preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
    _preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
    _preview.material = _material
    add_child(_preview)
    var load_b := Button.new()
    load_b.text = "Load drawing…"
    load_b.pressed.connect(_on_load_texture)
    add_child(load_b)
    _slider("Fill tolerance", "tolerance", 0.0, 1.0)
    _slider("Gap close", "gap_close", 0.0, 4.0)
    _slider("Line threshold", "line_threshold", 0.0, 1.0)
    _apply()


func set_style(index: int, color: Color) -> void:
    style_index = index
    fill_color = color
    _style_label.text = "Style %d" % index
    _apply()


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
    _material.set_shader_parameter("fill_color", fill_color)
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
