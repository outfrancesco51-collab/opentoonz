class_name ToonzOnionSkin
extends RefCounted
## Builds/updates the onion-skin ShaderMaterial (shaders/onion_skin.gdshader)
## and resolves previous/next drawing textures from a ToonzXSheetDocument,
## mirroring OpenToonz onion skin (red previous, green next by default).

const SHADER_PATH := "res://addons/opentoonz/shaders/onion_skin.gdshader"

var material: ShaderMaterial
var enabled: bool = true
var prev_range: int = 1
var next_range: int = 1
var prev_opacity: float = 0.45
var next_opacity: float = 0.45
var prev_tint: Color = Color(1.0, 0.25, 0.2)
var next_tint: Color = Color(0.2, 0.85, 0.35)
var tint_neighbours: bool = true


func _init() -> void:
    material = ShaderMaterial.new()
    material.shader = load(SHADER_PATH)
    apply_settings()


func apply_settings() -> void:
    material.set_shader_parameter("onion_enabled", enabled)
    material.set_shader_parameter("prev_opacity", prev_opacity)
    material.set_shader_parameter("next_opacity", next_opacity)
    material.set_shader_parameter("prev_tint", prev_tint)
    material.set_shader_parameter("next_tint", next_tint)
    material.set_shader_parameter("tint_neighbours", tint_neighbours)


## Label of the drawing `offset` distinct drawings away from `frame`
## in one column (offset -1 = previous drawing, +1 = next), "" if none.
static func neighbour_label(doc: ToonzXSheetDocument, column: int,
        frame: int, offset: int) -> String:
    if doc == null or column < 0 or column >= doc.columns.size() or offset == 0:
        return ""
    var cells: Array = doc.columns[column]["cells"]
    var current := -1
    for i in cells.size():
        var s := int(cells[i].get("start", 0))
        if frame >= s and frame < s + int(cells[i].get("length", 1)):
            current = i
    if current < 0:
        return ""
    var target := current + offset
    if target < 0 or target >= cells.size():
        return ""
    return String(cells[target].get("label", ""))


## Point the material at prev/next textures resolved as
## "<texture_base_path>/<label>.png" (same convention as OpenToonzPlayer).
func update_neighbours(doc: ToonzXSheetDocument, column: int, frame: int,
        texture_base_path: String) -> void:
    apply_settings()
    material.set_shader_parameter("prev_texture",
            _texture_for(doc, column, frame, -prev_range, texture_base_path))
    material.set_shader_parameter("next_texture",
            _texture_for(doc, column, frame, next_range, texture_base_path))


func _texture_for(doc: ToonzXSheetDocument, column: int, frame: int,
        offset: int, base: String) -> Texture2D:
    var label := neighbour_label(doc, column, frame, offset)
    if label.is_empty() or base.is_empty():
        return null
    var path := base.path_join(label + ".png")
    if ResourceLoader.exists(path):
        return load(path)
    return null
