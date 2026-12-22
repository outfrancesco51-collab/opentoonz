class_name ToonzPalette
extends RefCounted
## OpenToonz-style palette: named styles (index, name, color), like the
## Palette room in OpenToonz. Import/export JSON and GIMP .gpl (the format
## OpenToonz palettes can be exchanged with). Styles are plain data here;
## painting into .pli levels happens in OpenToonz, not in Godot.

signal changed

## Array of {index:int, name:String, color:Color}
var styles: Array = []
var palette_name: String = "Palette"


func _init() -> void:
    styles = [
        {"index": 0, "name": "Transparent", "color": Color(0, 0, 0, 0)},
        {"index": 1, "name": "Ink", "color": Color(0.05, 0.05, 0.08)},
        {"index": 2, "name": "Skin", "color": Color(0.98, 0.80, 0.66)},
        {"index": 3, "name": "Shadow", "color": Color(0.55, 0.45, 0.60)},
        {"index": 4, "name": "Highlight", "color": Color(1, 0.98, 0.90)},
        {"index": 5, "name": "Red", "color": Color(0.85, 0.15, 0.18)},
        {"index": 6, "name": "Blue", "color": Color(0.15, 0.35, 0.85)},
        {"index": 7, "name": "Green", "color": Color(0.20, 0.70, 0.35)},
    ]


func add_style(name: String, color: Color) -> int:
    var idx := styles.size()
    styles.append({"index": idx, "name": name, "color": color})
    changed.emit()
    return idx


func set_style(index: int, name: String, color: Color) -> void:
    for s in styles:
        if int(s["index"]) == index:
            s["name"] = name
            s["color"] = color
            changed.emit()
            return
    add_style(name, color)


func remove_style(index: int) -> void:
    styles = styles.filter(func(s): return int(s["index"]) != index)
    changed.emit()


func color_of(index: int) -> Color:
    for s in styles:
        if int(s["index"]) == index:
            return s["color"]
    return Color.MAGENTA


func to_dictionary() -> Dictionary:
    var out: Array = []
    for s in styles:
        var c: Color = s["color"]
        out.append({"index": int(s["index"]), "name": String(s["name"]),
                "color": [c.r, c.g, c.b, c.a]})
    return {"name": palette_name, "styles": out}


func load_dictionary(data: Dictionary) -> bool:
    palette_name = String(data.get("name", "Palette"))
    styles = []
    for s in data.get("styles", []):
        if typeof(s) != TYPE_DICTIONARY:
            continue
        var rgba: Array = s.get("color", [1, 0, 1, 1])
        var c := Color(float(rgba[0]), float(rgba[1]), float(rgba[2]),
                float(rgba[3]) if rgba.size() > 3 else 1.0)
        styles.append({"index": int(s.get("index", styles.size())),
                "name": String(s.get("name", "Style")), "color": c})
    changed.emit()
    return not styles.is_empty()


func save_json(path: String) -> bool:
    var f := FileAccess.open(path, FileAccess.WRITE)
    if f == null:
        return false
    f.store_string(JSON.stringify(to_dictionary(), "\t"))
    return true


func load_json(path: String) -> bool:
    if not FileAccess.file_exists(path):
        return false
    var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
    return typeof(parsed) == TYPE_DICTIONARY and load_dictionary(parsed)


## GIMP palette (.gpl) export, readable by OpenToonz/Krita/GIMP.
func to_gpl() -> String:
    var lines: Array[String] = ["GIMP Palette", "Name: " + palette_name,
            "Columns: 8", "#"]
    for s in styles:
        var c: Color = s["color"]
        lines.append("%d %d %d\t%s" % [roundi(c.r * 255.0), roundi(c.g * 255.0),
                roundi(c.b * 255.0), String(s["name"])])
    return "\n".join(lines) + "\n"


func save_gpl(path: String) -> bool:
    var f := FileAccess.open(path, FileAccess.WRITE)
    if f == null:
        return false
    f.store_string(to_gpl())
    return true


func load_gpl(path: String) -> bool:
    if not FileAccess.file_exists(path):
        return false
    var parsed_styles: Array = []
    for line in FileAccess.get_file_as_string(path).split("\n"):
        var t := line.strip_edges()
        if t.is_empty() or t.begins_with("#") or t.begins_with("GIMP"):
            continue
        if t.begins_with("Name:"):
            palette_name = t.trim_prefix("Name:").strip_edges()
            continue
        if t.begins_with("Columns:"):
            continue
        var parts := t.split("\t")
        var rgb := parts[0].split(" ", false)
        if rgb.size() < 3:
            continue
        var c := Color(int(rgb[0]) / 255.0, int(rgb[1]) / 255.0, int(rgb[2]) / 255.0)
        var nm := parts[1].strip_edges() if parts.size() > 1 else "Style %d" % parsed_styles.size()
        parsed_styles.append({"index": parsed_styles.size(), "name": nm, "color": c})
    if parsed_styles.is_empty():
        return false
    styles = parsed_styles
    changed.emit()
    return true
