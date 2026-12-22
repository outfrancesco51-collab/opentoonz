@tool
class_name ToonzFxGraphEditor
extends VBoxContainer
## "Toonz FX" main-screen tab: the OpenToonz FX schematic inside Godot.
## GraphEdit nodes (Xsheet/Level, Blur, Glow, Chromatic, 35mm Grain,
## Vignette, Halftone, Posterize, Color Adjust, Scanline, Output) with
## parameter sliders, connections and JSON save/load. "Apply to scene"
## pushes the flattened chain into a ShaderMaterial on a full-screen
## ColorRect in the edited scene (cel_film_35mm or cel_digital_fx).

var graph: ToonzFxGraph
var _edit: GraphEdit
var _status: Label
var _shader_choice: OptionButton
var _graph_nodes: Dictionary = {} # id -> GraphNode


func _ready() -> void:
    graph = ToonzFxGraph.default_cel_film()
    var toolbar := HBoxContainer.new()
    add_child(toolbar)
    var add_menu := MenuButton.new()
    add_menu.text = "Add FX Node"
    var popup := add_menu.get_popup()
    var types := ToonzFxGraph.NODE_DEFS.keys()
    for i in types.size():
        popup.add_item(String(ToonzFxGraph.NODE_DEFS[types[i]]["title"]), i)
    popup.id_pressed.connect(func(id): _add_node(types[id]))
    toolbar.add_child(add_menu)
    _add_button(toolbar, "Cel 35mm preset", func(): _load_graph(ToonzFxGraph.default_cel_film()))
    _add_button(toolbar, "Digital preset", _digital_preset)
    _add_button(toolbar, "Open JSON", _on_open)
    _add_button(toolbar, "Save JSON", _on_save)
    _shader_choice = OptionButton.new()
    _shader_choice.add_item("cel_film_35mm", 0)
    _shader_choice.add_item("cel_digital_fx", 1)
    toolbar.add_child(_shader_choice)
    _add_button(toolbar, "Apply to scene", _apply_to_scene)
    _status = Label.new()
    _status.text = "Toonz FX: connect Xsheet -> ... -> Output, then Apply to scene"
    add_child(_status)
    _edit = GraphEdit.new()
    _edit.size_flags_vertical = Control.SIZE_EXPAND_FILL
    _edit.connection_request.connect(_on_connection_request)
    _edit.disconnection_request.connect(_on_disconnection_request)
    _edit.delete_nodes_request.connect(_on_delete_nodes)
    add_child(_edit)
    _rebuild()


func _add_button(parent: Container, text: String, fn: Callable) -> void:
    var b := Button.new()
    b.text = text
    b.pressed.connect(fn)
    parent.add_child(b)


func _digital_preset() -> void:
    var g := ToonzFxGraph.new()
    var a := g.add_node("xsheet", Vector2(40, 160))
    var b := g.add_node("posterize", Vector2(300, 160))
    var c := g.add_node("glow", Vector2(560, 160))
    var d := g.add_node("chromatic", Vector2(820, 160))
    var e := g.add_node("scanline", Vector2(1080, 160))
    var f := g.add_node("output", Vector2(1340, 160))
    g.connect_nodes(a, b)
    g.connect_nodes(b, c)
    g.connect_nodes(c, d)
    g.connect_nodes(d, e)
    g.connect_nodes(e, f)
    _shader_choice.selected = 1
    _load_graph(g)


func _load_graph(g: ToonzFxGraph) -> void:
    graph = g
    _rebuild()


func _add_node(type: String) -> void:
    var id := graph.add_node(type, Vector2(200, 200) + Vector2(
            randf_range(0, 160), randf_range(0, 160)))
    if id >= 0:
        _rebuild()


func _rebuild() -> void:
    for child in _edit.get_children():
        if child is GraphNode:
            _edit.remove_child(child)
            child.queue_free()
    _graph_nodes.clear()
    for n in graph.nodes:
        var gn := _make_graph_node(n)
        _edit.add_child(gn)
        _graph_nodes[int(n["id"])] = gn
    for c in graph.connections:
        var from_gn: GraphNode = _graph_nodes.get(int(c["from"]))
        var to_gn: GraphNode = _graph_nodes.get(int(c["to"]))
        if from_gn != null and to_gn != null:
            _edit.connect_node(from_gn.name, 0, to_gn.name, 0)
    _update_status()


func _make_graph_node(n: Dictionary) -> GraphNode:
    var type := String(n["type"])
    var def: Dictionary = ToonzFxGraph.NODE_DEFS[type]
    var gn := GraphNode.new()
    gn.name = "node_%d" % int(n["id"])
    gn.title = String(def["title"])
    gn.position_offset = Vector2(float(n["pos"][0]), float(n["pos"][1]))
    gn.set_meta("fx_id", int(n["id"]))
    var row := 0
    var params: Dictionary = def["params"]
    if params.is_empty():
        var l := Label.new()
        l.text = "—"
        gn.add_child(l)
        row = 1
    for key in params:
        var box := HBoxContainer.new()
        var label := Label.new()
        label.text = key
        label.custom_minimum_size.x = 110
        box.add_child(label)
        var slider := HSlider.new()
        slider.min_value = float(params[key][1])
        slider.max_value = float(params[key][2])
        slider.step = (slider.max_value - slider.min_value) / 200.0
        slider.value = float(n["params"].get(key, params[key][0]))
        slider.custom_minimum_size.x = 130
        var value_label := Label.new()
        value_label.text = str(snappedf(slider.value, 0.001))
        slider.value_changed.connect(func(v):
            graph.set_param(int(n["id"]), key, v)
            value_label.text = str(snappedf(v, 0.001))
            _update_status())
        box.add_child(slider)
        box.add_child(value_label)
        gn.add_child(box)
        row += 1
    var has_input := int(def["inputs"]) > 0
    var has_output := type != "output"
    gn.set_slot(0, has_input, 0, Color(0.4, 0.8, 1.0),
            has_output, 0, Color(1.0, 0.7, 0.3))
    gn.position_offset_changed.connect(func():
        var node := graph.node_by_id(int(n["id"]))
        if not node.is_empty():
            node["pos"] = [gn.position_offset.x, gn.position_offset.y])
    return gn


func _id_of(node_name: StringName) -> int:
    var gn := _edit.get_node_or_null(NodePath(node_name)) as GraphNode
    return int(gn.get_meta("fx_id", -1)) if gn != null else -1


func _on_connection_request(from_node: StringName, _from_port: int,
        to_node: StringName, _to_port: int) -> void:
    if graph.connect_nodes(_id_of(from_node), _id_of(to_node)):
        _rebuild()
    else:
        _status.text = "Connection refused (one input per node, no self-loop)"


func _on_disconnection_request(from_node: StringName, _from_port: int,
        to_node: StringName, _to_port: int) -> void:
    graph.disconnect_nodes(_id_of(from_node), _id_of(to_node))
    _rebuild()


func _on_delete_nodes(nodes_to_delete: Array) -> void:
    for node_name in nodes_to_delete:
        graph.remove_node(_id_of(node_name))
    _rebuild()


func _update_status() -> void:
    var chain := graph.chain_to_output()
    var names: Array[String] = []
    for n in chain:
        names.append(String(ToonzFxGraph.NODE_DEFS[n["type"]]["title"]))
    _status.text = "Chain: " + (" -> ".join(names) if not names.is_empty()
            else "(no Output chain)")


func _on_open() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
    dlg.filters = PackedStringArray(["*.json ; FX graph JSON"])
    dlg.file_selected.connect(func(path):
        if graph.load_file(path):
            _rebuild())
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


func _on_save() -> void:
    var dlg := EditorFileDialog.new()
    dlg.file_mode = EditorFileDialog.FILE_MODE_SAVE_FILE
    dlg.filters = PackedStringArray(["*.json ; FX graph JSON"])
    dlg.file_selected.connect(func(path):
        _status.text = "Saved " + path if graph.save_file(path) else "Save failed")
    add_child(dlg)
    dlg.popup_centered_ratio(0.6)


## Create/update "ToonzFxOverlay" ColorRect in the edited scene and push
## the flattened graph parameters into its ShaderMaterial.
func _apply_to_scene() -> void:
    if not Engine.is_editor_hint():
        return
    var root := EditorInterface.get_edited_scene_root()
    if root == null:
        _status.text = "Open a scene first"
        return
    var overlay := root.get_node_or_null("ToonzFxOverlay") as ColorRect
    if overlay == null:
        overlay = ColorRect.new()
        overlay.name = "ToonzFxOverlay"
        overlay.set_anchors_preset(Control.PRESET_FULL_RECT)
        overlay.mouse_filter = Control.MOUSE_FILTER_IGNORE
        root.add_child(overlay)
        overlay.owner = root
    var shader_file := "cel_film_35mm.gdshader" if _shader_choice.selected == 0 \
            else "cel_digital_fx.gdshader"
    var material := ShaderMaterial.new()
    material.shader = load("res://addons/opentoonz/shaders/" + shader_file)
    graph.apply_to_material(material)
    overlay.material = material
    _status.text = "Applied %s chain to ToonzFxOverlay" % shader_file
