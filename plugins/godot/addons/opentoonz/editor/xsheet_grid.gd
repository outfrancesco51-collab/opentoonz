@tool
class_name ToonzXSheetGrid
extends Control
## The Toonz-XSheet grid: frames run vertically (1-based numbers on the
## left, like OpenToonz), columns horizontally with level names on top.
## Cells show drawing labels, held frames show the OpenToonz hold marks,
## the playhead row is highlighted and onion-skin range rows are tinted.
## Click/drag selects (column, frame range); double-click edits a label.

signal selection_changed(column: int, from_frame: int, to_frame: int)
signal frame_scrubbed(frame: int)
signal cell_edit_requested(column: int, frame: int)

const HEADER_H := 26.0
const ROW_H := 20.0
const FRAME_NUM_W := 52.0
const COL_W := 104.0

var document: ToonzXSheetDocument
var playhead_frame: int = 0
var onion_enabled: bool = false
var onion_prev: int = 1
var onion_next: int = 1
var sel_column: int = 0
var sel_from: int = 0
var sel_to: int = 0

var _dragging := false


func _ready() -> void:
    mouse_filter = MOUSE_FILTER_STOP
    custom_minimum_size = Vector2(FRAME_NUM_W + COL_W * 4.0, 320.0)


func set_document(doc: ToonzXSheetDocument) -> void:
    document = doc
    if document != null and not document.changed.is_connected(queue_redraw):
        document.changed.connect(queue_redraw)
    _update_size()
    queue_redraw()


func set_playhead(frame: int) -> void:
    playhead_frame = frame
    queue_redraw()


func _update_size() -> void:
    if document == null:
        return
    custom_minimum_size = Vector2(
            FRAME_NUM_W + COL_W * maxi(1, document.columns.size()),
            HEADER_H + ROW_H * maxi(1, document.frame_count))


func _cell_rect(column: int, frame: int) -> Rect2:
    return Rect2(FRAME_NUM_W + column * COL_W, HEADER_H + frame * ROW_H,
            COL_W, ROW_H)


func _pos_to_cell(pos: Vector2) -> Vector2i:
    var column := int((pos.x - FRAME_NUM_W) / COL_W)
    var frame := int((pos.y - HEADER_H) / ROW_H)
    if document != null:
        column = clampi(column, 0, maxi(0, document.columns.size() - 1))
        frame = clampi(frame, 0, maxi(0, document.frame_count - 1))
    return Vector2i(column, frame)


func _gui_input(event: InputEvent) -> void:
    if document == null:
        return
    if event is InputEventMouseButton:
        var mb := event as InputEventMouseButton
        if mb.button_index == MOUSE_BUTTON_LEFT:
            var cell := _pos_to_cell(mb.position)
            if mb.double_click:
                cell_edit_requested.emit(cell.x, cell.y)
            elif mb.pressed:
                _dragging = true
                sel_column = cell.x
                sel_from = cell.y
                sel_to = cell.y
                playhead_frame = cell.y
                selection_changed.emit(sel_column, sel_from, sel_to)
                frame_scrubbed.emit(cell.y)
                queue_redraw()
            else:
                _dragging = false
    elif event is InputEventMouseMotion and _dragging:
        var cell := _pos_to_cell((event as InputEventMouseMotion).position)
        sel_to = cell.y
        playhead_frame = cell.y
        selection_changed.emit(sel_column, mini(sel_from, sel_to),
                maxi(sel_from, sel_to))
        frame_scrubbed.emit(cell.y)
        queue_redraw()


func _draw() -> void:
    var font := get_theme_default_font()
    var bg := Color(0.13, 0.13, 0.15)
    draw_rect(Rect2(Vector2.ZERO, size), bg)
    if document == null:
        draw_string(font, Vector2(16, 32), "Open an xsheet JSON to start",
                HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(0.8, 0.8, 0.8))
        return
    # Column headers (level names, like OpenToonz column headers).
    for c in document.columns.size():
        var rect := Rect2(FRAME_NUM_W + c * COL_W, 0, COL_W, HEADER_H)
        draw_rect(rect, Color(0.20, 0.20, 0.24))
        draw_rect(rect, Color(0.35, 0.35, 0.40), false, 1.0)
        draw_string(font, rect.position + Vector2(6, 17),
                String(document.columns[c]["name"]),
                HORIZONTAL_ALIGNMENT_LEFT, COL_W - 8, 13, Color.WHITE)
    draw_rect(Rect2(0, 0, FRAME_NUM_W, HEADER_H), Color(0.20, 0.20, 0.24))
    draw_string(font, Vector2(6, 17), "Frame", HORIZONTAL_ALIGNMENT_LEFT, -1,
            12, Color(0.85, 0.85, 0.85))
    var sel_lo := mini(sel_from, sel_to)
    var sel_hi := maxi(sel_from, sel_to)
    for frame in document.frame_count:
        var y := HEADER_H + frame * ROW_H
        var is_second := document.fps > 0.0 and frame % int(document.fps) == 0
        # Frame number gutter (1-based, bold every second like OpenToonz).
        draw_rect(Rect2(0, y, FRAME_NUM_W, ROW_H),
                Color(0.24, 0.24, 0.28) if is_second else Color(0.17, 0.17, 0.20))
        draw_string(font, Vector2(6, y + 14), str(frame + 1),
                HORIZONTAL_ALIGNMENT_LEFT, -1, 12,
                Color.WHITE if is_second else Color(0.75, 0.75, 0.75))
        # Onion-skin range tint + playhead row.
        if onion_enabled and frame >= playhead_frame - onion_prev \
                and frame < playhead_frame:
            draw_rect(Rect2(FRAME_NUM_W, y, size.x - FRAME_NUM_W, ROW_H),
                    Color(1.0, 0.25, 0.2, 0.10))
        if onion_enabled and frame > playhead_frame \
                and frame <= playhead_frame + onion_next:
            draw_rect(Rect2(FRAME_NUM_W, y, size.x - FRAME_NUM_W, ROW_H),
                    Color(0.2, 0.85, 0.35, 0.10))
        if frame == playhead_frame:
            draw_rect(Rect2(0, y, size.x, ROW_H), Color(0.95, 0.55, 0.15, 0.35))
        for c in document.columns.size():
            var rect := _cell_rect(c, frame)
            draw_rect(rect, Color(0.30, 0.30, 0.34), false, 1.0)
            var cell := document.cell_at(c, frame)
            if cell.is_empty():
                continue
            var start := int(cell.get("start", 0))
            if frame == start:
                draw_rect(rect.grow(-1), Color(0.25, 0.38, 0.55))
                draw_string(font, rect.position + Vector2(6, 14),
                        String(cell.get("label", "")),
                        HORIZONTAL_ALIGNMENT_LEFT, COL_W - 8, 12, Color.WHITE)
            else:
                # Hold mark, like the vertical line in OpenToonz exposures.
                draw_rect(rect.grow(-1), Color(0.19, 0.26, 0.38))
                draw_line(rect.position + Vector2(COL_W * 0.5, 3),
                        rect.position + Vector2(COL_W * 0.5, ROW_H - 3),
                        Color(0.65, 0.75, 0.9), 2.0)
            if c == sel_column and frame >= sel_lo and frame <= sel_hi:
                draw_rect(rect, Color(1.0, 0.85, 0.25), false, 2.0)
