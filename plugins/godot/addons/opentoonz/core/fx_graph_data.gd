class_name ToonzFxGraph
extends RefCounted
## OpenToonz FX schematic data model for the Godot "Toonz FX" tab.
##
## Node types mirror the OpenToonz FX room (level/xsheet input, blur, glow,
## color adjust, output) plus cel-animation film/digital filters. The graph
## serializes to JSON and flattens the chain feeding Output into shader
## parameters for shaders/cel_film_35mm.gdshader and
## shaders/cel_digital_fx.gdshader, so a graph built in the editor drives
## a real ShaderMaterial at runtime. It does NOT execute OpenToonz .tnz
## FX nodes or render .pli levels.

signal changed

## node_type -> {title, inputs, params:{name:[default,min,max]}}
const NODE_DEFS := {
    "xsheet": {"title": "Xsheet / Level", "inputs": 0, "params": {}},
    "blur": {"title": "Blur", "inputs": 1,
            "params": {"radius": [2.0, 0.0, 32.0]}},
    "glow": {"title": "Glow / Bloom", "inputs": 1,
            "params": {"strength": [0.6, 0.0, 3.0], "threshold": [0.7, 0.0, 1.0]}},
    "chromatic": {"title": "Chromatic Aberration", "inputs": 1,
            "params": {"amount": [0.004, 0.0, 0.05]}},
    "grain35": {"title": "35mm Grain + Flicker", "inputs": 1,
            "params": {"grain": [0.25, 0.0, 1.0], "flicker": [0.05, 0.0, 0.5],
                    "gate_weave": [0.0015, 0.0, 0.02], "scratches": [0.3, 0.0, 1.0]}},
    "vignette": {"title": "Vignette", "inputs": 1,
            "params": {"amount": [0.45, 0.0, 1.0]}},
    "halftone": {"title": "Halftone / Screentone", "inputs": 1,
            "params": {"scale": [90.0, 10.0, 300.0], "angle": [0.4, 0.0, 3.14159]}},
    "posterize": {"title": "Posterize (cel steps)", "inputs": 1,
            "params": {"steps": [6.0, 2.0, 32.0]}},
    "color": {"title": "Color Adjust", "inputs": 1,
            "params": {"saturation": [1.1, 0.0, 3.0], "contrast": [1.05, 0.0, 3.0],
                    "brightness": [0.0, -1.0, 1.0]}},
    "scanline": {"title": "Scanline / CRT", "inputs": 1,
            "params": {"amount": [0.25, 0.0, 1.0]}},
    "output": {"title": "Output", "inputs": 1, "params": {}},
}

## Array of {id:int, type:String, pos:[x,y], params:Dictionary}
var nodes: Array = []
## Array of {from:int, to:int}
var connections: Array = []
var _next_id: int = 1


func add_node(type: String, pos: Vector2 = Vector2.ZERO) -> int:
    if not NODE_DEFS.has(type):
        return -1
    var params := {}
    for key in NODE_DEFS[type]["params"]:
        params[key] = NODE_DEFS[type]["params"][key][0]
    var id := _next_id
    _next_id += 1
    nodes.append({"id": id, "type": type, "pos": [pos.x, pos.y], "params": params})
    changed.emit()
    return id


func remove_node(id: int) -> void:
    nodes = nodes.filter(func(n): return int(n["id"]) != id)
    connections = connections.filter(
            func(c): return int(c["from"]) != id and int(c["to"]) != id)
    changed.emit()


func node_by_id(id: int) -> Dictionary:
    for n in nodes:
        if int(n["id"]) == id:
            return n
    return {}


func connect_nodes(from_id: int, to_id: int) -> bool:
    var src := node_by_id(from_id)
    var dst := node_by_id(to_id)
    if src.is_empty() or dst.is_empty() or from_id == to_id:
        return false
    if int(NODE_DEFS[dst["type"]]["inputs"]) < 1:
        return false
    # One input per node, like the OpenToonz schematic chain.
    connections = connections.filter(func(c): return int(c["to"]) != to_id)
    connections.append({"from": from_id, "to": to_id})
    changed.emit()
    return true


func disconnect_nodes(from_id: int, to_id: int) -> void:
    connections = connections.filter(
            func(c): return not (int(c["from"]) == from_id and int(c["to"]) == to_id))
    changed.emit()


func set_param(id: int, key: String, value: float) -> void:
    var n := node_by_id(id)
    if n.is_empty() or not NODE_DEFS[n["type"]]["params"].has(key):
        return
    var range_def: Array = NODE_DEFS[n["type"]]["params"][key]
    n["params"][key] = clampf(value, float(range_def[1]), float(range_def[2]))
    changed.emit()


## Ordered node types from Xsheet input to Output (the active chain).
func chain_to_output() -> Array:
    var output_id := -1
    for n in nodes:
        if n["type"] == "output":
            output_id = int(n["id"])
    if output_id < 0:
        return []
    var chain: Array = []
    var seen := {}
    var current := output_id
    while current >= 0 and not seen.has(current):
        seen[current] = true
        var n := node_by_id(current)
        if n.is_empty():
            break
        chain.push_front(n)
        var prev := -1
        for c in connections:
            if int(c["to"]) == current:
                prev = int(c["from"])
        current = prev
    return chain


## Flatten the active chain into shader uniforms (both cel shaders share
## these names; unused ones stay at their neutral defaults).
func to_shader_params() -> Dictionary:
    var p := {
        "blur_radius": 0.0, "glow_strength": 0.0, "glow_threshold": 0.7,
        "chromatic_amount": 0.0, "grain_amount": 0.0, "flicker_amount": 0.0,
        "gate_weave": 0.0, "scratch_amount": 0.0, "vignette_amount": 0.0,
        "halftone_scale": 0.0, "halftone_angle": 0.4, "posterize_steps": 0.0,
        "saturation": 1.0, "contrast": 1.0, "brightness": 0.0,
        "scanline_amount": 0.0,
    }
    for n in chain_to_output():
        var params: Dictionary = n["params"]
        match String(n["type"]):
            "blur":
                p["blur_radius"] = float(params.get("radius", 0.0))
            "glow":
                p["glow_strength"] = float(params.get("strength", 0.0))
                p["glow_threshold"] = float(params.get("threshold", 0.7))
            "chromatic":
                p["chromatic_amount"] = float(params.get("amount", 0.0))
            "grain35":
                p["grain_amount"] = float(params.get("grain", 0.0))
                p["flicker_amount"] = float(params.get("flicker", 0.0))
                p["gate_weave"] = float(params.get("gate_weave", 0.0))
                p["scratch_amount"] = float(params.get("scratches", 0.0))
            "vignette":
                p["vignette_amount"] = float(params.get("amount", 0.0))
            "halftone":
                p["halftone_scale"] = float(params.get("scale", 0.0))
                p["halftone_angle"] = float(params.get("angle", 0.4))
            "posterize":
                p["posterize_steps"] = float(params.get("steps", 0.0))
            "color":
                p["saturation"] = float(params.get("saturation", 1.0))
                p["contrast"] = float(params.get("contrast", 1.0))
                p["brightness"] = float(params.get("brightness", 0.0))
            "scanline":
                p["scanline_amount"] = float(params.get("amount", 0.0))
    return p


## Apply the flattened chain to a ShaderMaterial using either cel shader.
func apply_to_material(material: ShaderMaterial) -> void:
    var p := to_shader_params()
    for key in p:
        material.set_shader_parameter(key, p[key])


func to_dictionary() -> Dictionary:
    return {"schemaVersion": 1, "nodes": nodes.duplicate(true),
            "connections": connections.duplicate(true)}


func load_dictionary(data: Dictionary) -> bool:
    nodes = []
    connections = []
    _next_id = 1
    for n in data.get("nodes", []):
        if typeof(n) != TYPE_DICTIONARY or not NODE_DEFS.has(String(n.get("type", ""))):
            continue
        var id := int(n.get("id", _next_id))
        _next_id = maxi(_next_id, id + 1)
        var params := {}
        for key in NODE_DEFS[n["type"]]["params"]:
            params[key] = float(n.get("params", {}).get(
                    key, NODE_DEFS[n["type"]]["params"][key][0]))
        nodes.append({"id": id, "type": String(n["type"]),
                "pos": n.get("pos", [0, 0]), "params": params})
    for c in data.get("connections", []):
        if typeof(c) == TYPE_DICTIONARY:
            connections.append({"from": int(c.get("from", -1)),
                    "to": int(c.get("to", -1))})
    changed.emit()
    return true


func save_file(path: String) -> bool:
    var f := FileAccess.open(path, FileAccess.WRITE)
    if f == null:
        return false
    f.store_string(JSON.stringify(to_dictionary(), "\t"))
    return true


func load_file(path: String) -> bool:
    if not FileAccess.file_exists(path):
        return false
    var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
    return typeof(parsed) == TYPE_DICTIONARY and load_dictionary(parsed)


## Default cel-film chain: Xsheet -> Color -> Grain35 -> Vignette -> Output.
static func default_cel_film() -> ToonzFxGraph:
    var g := ToonzFxGraph.new()
    var a := g.add_node("xsheet", Vector2(40, 160))
    var b := g.add_node("color", Vector2(300, 160))
    var c := g.add_node("grain35", Vector2(560, 160))
    var d := g.add_node("vignette", Vector2(820, 160))
    var e := g.add_node("output", Vector2(1080, 160))
    g.connect_nodes(a, b)
    g.connect_nodes(b, c)
    g.connect_nodes(c, d)
    g.connect_nodes(d, e)
    return g
