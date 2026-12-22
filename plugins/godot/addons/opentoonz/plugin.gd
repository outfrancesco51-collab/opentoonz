@tool
extends EditorPlugin
## OpenToonz addon entry point (Godot 4).
##
## Native GDExtension classes (when bin/ + opentoonz.gdextension present):
## OpenToonzPlayer (Node2D), OpenToonzXsheet (Resource), OpenToonzCanvas.
## GDScript classes exposed to GDScript via class_name:
## ToonzXSheetDocument, ToonzPalette, ToonzFxGraph, ToonzOnionSkin,
## OpenToonzPlayerScript / OpenToonzCanvasScript (no-native fallbacks).
##
## Editor UI, mirroring the OpenToonz rooms inside Godot:
## - "Toonz-XSheet" bottom panel (under the animation area): xsheet grid,
##   playhead, 1's/2's/3's/4's, onion skin.
## - "Toonz FX" main-screen tab: FX schematic GraphEdit + cel shaders.
## - Palette / Cleanup / Ink & Paint docks on the right.

const PlayerScript := preload("res://addons/opentoonz/opentoonz_player.gd")
const CanvasScript := preload("res://addons/opentoonz/opentoonz_canvas.gd")
const XSheetDock := preload("res://addons/opentoonz/editor/toonz_xsheet_dock.gd")
const FxEditor := preload("res://addons/opentoonz/editor/fx_graph_editor.gd")
const PaletteDock := preload("res://addons/opentoonz/editor/palette_dock.gd")
const CleanupDock := preload("res://addons/opentoonz/editor/cleanup_dock.gd")
const InkPaintDock := preload("res://addons/opentoonz/editor/inkpaint_dock.gd")

var _xsheet_dock: Control
var _fx_editor: Control
var _palette_dock: Control
var _cleanup_dock: Control
var _inkpaint_dock: Control


func _enter_tree() -> void:
    add_custom_type("OpenToonzPlayerScript", "Node2D", PlayerScript, null)
    add_custom_type("OpenToonzCanvasScript", "Node2D", CanvasScript, null)
    _xsheet_dock = XSheetDock.new()
    _xsheet_dock.name = "Toonz-XSheet"
    add_control_to_bottom_panel(_xsheet_dock, "Toonz-XSheet")
    _fx_editor = FxEditor.new()
    _fx_editor.name = "ToonzFX"
    EditorInterface.get_editor_main_screen().add_child(_fx_editor)
    _make_visible(false)
    _palette_dock = PaletteDock.new()
    _palette_dock.name = "Toonz Palette"
    add_control_to_dock(DOCK_SLOT_RIGHT_UL, _palette_dock)
    _cleanup_dock = CleanupDock.new()
    _cleanup_dock.name = "Toonz Cleanup"
    add_control_to_dock(DOCK_SLOT_RIGHT_UL, _cleanup_dock)
    _inkpaint_dock = InkPaintDock.new()
    _inkpaint_dock.name = "Toonz Ink & Paint"
    add_control_to_dock(DOCK_SLOT_RIGHT_UL, _inkpaint_dock)
    # Palette selection drives Ink & Paint, like the OpenToonz rooms.
    _palette_dock.style_selected.connect(_inkpaint_dock.set_style)


func _exit_tree() -> void:
    remove_custom_type("OpenToonzPlayerScript")
    remove_custom_type("OpenToonzCanvasScript")
    if _xsheet_dock != null:
        remove_control_from_bottom_panel(_xsheet_dock)
        _xsheet_dock.queue_free()
    if _fx_editor != null:
        _fx_editor.queue_free()
    for dock in [_palette_dock, _cleanup_dock, _inkpaint_dock]:
        if dock != null:
            remove_control_from_docks(dock)
            dock.queue_free()


func _has_main_screen() -> bool:
    return true


func _make_visible(visible: bool) -> void:
    if _fx_editor != null:
        _fx_editor.visible = visible


func _get_plugin_name() -> String:
    return "Toonz FX"


func _get_plugin_icon() -> Texture2D:
    return EditorInterface.get_editor_theme().get_icon("Animation", "EditorIcons")
