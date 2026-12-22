class_name ToonzXSheetDocument
extends RefCounted
## Editable OpenToonz xsheet timing document (JSON schema v1).
##
## This is the data model behind the Toonz-XSheet editor dock. It loads and
## saves the same JSON produced by tools/godot_export.py and consumed by the
## native OpenToonzPlayer / OpenToonzXsheet classes, and implements the
## classic OpenToonz exposure operations: 1's / 2's / 3's / 4's re-timing
## (each drawing held for N frames), frame insert/delete and cell editing.
##
## Frames are 0-based. A cell covers start .. start + length - 1.
## It edits TIMING ONLY: .pli/.tlv drawing data is not read or written here.

signal changed

var fps: float = 24.0
var frame_count: int = 0
## Array of {name:String, type:String, cells:Array[{start,length,label,...}]}
var columns: Array = []
var source_path: String = ""


static func from_dictionary(data: Dictionary) -> ToonzXSheetDocument:
    var doc := ToonzXSheetDocument.new()
    doc.load_dictionary(data)
    return doc


func load_dictionary(data: Dictionary) -> bool:
    fps = float(data.get("fps", 24.0))
    frame_count = int(data.get("frameCount", 0))
    columns = []
    for col in data.get("columns", []):
        if typeof(col) != TYPE_DICTIONARY:
            continue
        var cells: Array = []
        for cell in col.get("cells", []):
            if typeof(cell) == TYPE_DICTIONARY:
                cells.append(cell.duplicate(true))
        cells.sort_custom(func(a, b): return int(a.get("start", 0)) < int(b.get("start", 0)))
        columns.append({
            "name": String(col.get("name", "Col")),
            "type": String(col.get("type", "level")),
            "cells": cells,
        })
    if frame_count <= 0:
        frame_count = _computed_frame_count()
    changed.emit()
    return true


func load_file(path: String) -> bool:
    if not FileAccess.file_exists(path):
        return false
    var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
    if typeof(parsed) != TYPE_DICTIONARY:
        return false
    source_path = path
    return load_dictionary(parsed)


func to_dictionary() -> Dictionary:
    return {
        "schemaVersion": 1,
        "fps": fps,
        "frameCount": frame_count,
        "columns": columns.duplicate(true),
    }


func save_file(path: String) -> bool:
    var f := FileAccess.open(path, FileAccess.WRITE)
    if f == null:
        return false
    f.store_string(JSON.stringify(to_dictionary(), "\t"))
    source_path = path
    return true


func _computed_frame_count() -> int:
    var end := 0
    for col in columns:
        for cell in col["cells"]:
            end = maxi(end, int(cell.get("start", 0)) + int(cell.get("length", 1)))
    return end


## Cell dictionary covering (column, frame), or {} when empty.
func cell_at(column: int, frame: int) -> Dictionary:
    if column < 0 or column >= columns.size():
        return {}
    for cell in columns[column]["cells"]:
        var s := int(cell.get("start", 0))
        if frame >= s and frame < s + int(cell.get("length", 1)):
            return cell
    return {}


## [{column, name, label}] active at frame, like the native player.
func active_cells(frame: int) -> Array:
    var out: Array = []
    for i in columns.size():
        var cell := cell_at(i, frame)
        if not cell.is_empty():
            out.append({"column": i, "name": columns[i]["name"],
                    "label": String(cell.get("label", ""))})
    return out


## OpenToonz "on N's" re-timing: every distinct drawing in the selected
## range of one column is held for exactly `step` frames (1's, 2's, 3's,
## 4's...). Drawings keep their order; the range keeps its total length,
## so trailing drawings are dropped and the last drawing is extended when
## the new timing is shorter than the range. Returns drawings re-timed.
func apply_step(column: int, step: int, from_frame: int = 0, to_frame: int = -1) -> int:
    if column < 0 or column >= columns.size() or step < 1:
        return 0
    if to_frame < 0:
        to_frame = frame_count - 1
    from_frame = clampi(from_frame, 0, maxi(0, frame_count - 1))
    to_frame = clampi(to_frame, from_frame, maxi(from_frame, frame_count - 1))
    var range_len := to_frame - from_frame + 1
    var drawings: Array = []
    var kept: Array = []
    for cell in columns[column]["cells"]:
        var s := int(cell.get("start", 0))
        var e := s + int(cell.get("length", 1)) - 1
        if e < from_frame or s > to_frame:
            kept.append(cell)
        elif drawings.is_empty() or drawings[-1].get("label", "") != cell.get("label", ""):
            drawings.append(cell.duplicate(true))
    if drawings.is_empty():
        return 0
    var cursor := from_frame
    var placed := 0
    for drawing in drawings:
        if cursor > to_frame:
            break
        var length := mini(step, to_frame - cursor + 1)
        # Last drawing absorbs the remainder so the range length is kept.
        if placed == drawings.size() - 1:
            length = to_frame - cursor + 1
        var cell: Dictionary = drawing
        cell["start"] = cursor
        cell["length"] = length
        kept.append(cell)
        cursor += length
        placed += 1
    if cursor <= to_frame and placed > 0:
        var last: Dictionary = kept[-1]
        last["length"] = int(last["length"]) + (to_frame - cursor + 1)
    kept.sort_custom(func(a, b): return int(a.get("start", 0)) < int(b.get("start", 0)))
    columns[column]["cells"] = kept
    changed.emit()
    return placed


## Insert `count` empty frames at `frame` in every column (OpenToonz
## "Insert Frame"): cells starting at/after shift right, a cell spanning
## the insert point grows (hold extended), frame_count grows.
func insert_frames(frame: int, count: int = 1) -> void:
    if count < 1:
        return
    for col in columns:
        for cell in col["cells"]:
            var s := int(cell.get("start", 0))
            var length := int(cell.get("length", 1))
            if s >= frame:
                cell["start"] = s + count
            elif frame < s + length:
                cell["length"] = length + count
    frame_count += count
    changed.emit()


## Delete `count` frames at `frame` in every column (OpenToonz
## "Delete Frame"): spanning cells shrink, later cells shift left.
func delete_frames(frame: int, count: int = 1) -> void:
    if count < 1 or frame_count <= count:
        return
    var end := frame + count
    for col in columns:
        var kept: Array = []
        for cell in col["cells"]:
            var s := int(cell.get("start", 0))
            var length := int(cell.get("length", 1))
            var e := s + length
            if e <= frame:
                kept.append(cell)
            elif s >= end:
                cell["start"] = s - count
                kept.append(cell)
            else:
                var new_len := length - (mini(e, end) - maxi(s, frame))
                if new_len > 0:
                    cell["start"] = mini(s, frame)
                    cell["length"] = new_len
                    kept.append(cell)
        col["cells"] = kept
    frame_count -= count
    changed.emit()


## Set/replace the drawing label at (column, frame) for `length` frames,
## trimming overlaps. Empty label clears the cell.
func set_cell(column: int, frame: int, label: String, length: int = 1) -> void:
    if column < 0 or column >= columns.size() or frame < 0 or length < 1:
        return
    var end := frame + length
    var kept: Array = []
    for cell in columns[column]["cells"]:
        var s := int(cell.get("start", 0))
        var e := s + int(cell.get("length", 1))
        if e <= frame or s >= end:
            kept.append(cell)
        else:
            if s < frame:
                var left: Dictionary = cell.duplicate(true)
                left["length"] = frame - s
                kept.append(left)
            if e > end:
                var right: Dictionary = cell.duplicate(true)
                right["start"] = end
                right["length"] = e - end
                kept.append(right)
    if not label.is_empty():
        kept.append({"start": frame, "length": length, "label": label})
    kept.sort_custom(func(a, b): return int(a.get("start", 0)) < int(b.get("start", 0)))
    columns[column]["cells"] = kept
    frame_count = maxi(frame_count, end)
    changed.emit()
