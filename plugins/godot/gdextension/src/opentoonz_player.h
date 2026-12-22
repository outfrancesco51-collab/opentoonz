#pragma once
// OpenToonzPlayer: native Node2D playing OpenToonz xsheet schema v1 timing.
// Draws, per column, the active cell: its texture when the cell carries a
// "texture"/"path" (or texture_base_path + label + ".png" exists), else an
// honest labeled placeholder. It does not render OpenToonz vector levels.
#include "opentoonz_xsheet.h"

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <map>
#include <string>

namespace godot {

class OpenToonzPlayer : public Node2D {
  GDCLASS(OpenToonzPlayer, Node2D)

protected:
  static void _bind_methods();

private:
  Ref<OpenToonzXsheet> xsheet;
  String xsheet_path;
  String texture_base_path;
  bool loop = true;
  bool autoplay = false;
  double playback_speed = 1.0;
  Vector2 cell_size = Vector2(640.0f, 360.0f);
  bool show_labels = true;
  bool show_strip = true;

  int current_frame = 0;
  bool playing = false;
  double accumulator = 0.0;
  std::map<std::string, Ref<Texture2D>> texture_cache;

  Ref<Texture2D> texture_for(const opentoonz::ActiveCell &cell);
  void set_frame(int p_frame, bool p_emit);

public:
  OpenToonzPlayer() = default;

  void _ready() override;
  void _process(double delta) override;
  void _draw() override;

  bool load_xsheet(const String &p_path);
  void set_xsheet(const Ref<OpenToonzXsheet> &p_xsheet);
  Ref<OpenToonzXsheet> get_xsheet() const { return xsheet; }
  void set_xsheet_path(const String &p_path);
  String get_xsheet_path() const { return xsheet_path; }
  void set_texture_base_path(const String &p_path) { texture_base_path = p_path; queue_redraw(); }
  String get_texture_base_path() const { return texture_base_path; }

  void set_loop(bool p_loop) { loop = p_loop; }
  bool get_loop() const { return loop; }
  void set_autoplay(bool p_autoplay) { autoplay = p_autoplay; }
  bool get_autoplay() const { return autoplay; }
  void set_playback_speed(double p_speed) { playback_speed = p_speed > 0.0 ? p_speed : 1.0; }
  double get_playback_speed() const { return playback_speed; }
  void set_cell_size(const Vector2 &p_size) { cell_size = p_size; queue_redraw(); }
  Vector2 get_cell_size() const { return cell_size; }
  void set_show_labels(bool p_show) { show_labels = p_show; queue_redraw(); }
  bool get_show_labels() const { return show_labels; }
  void set_show_strip(bool p_show) { show_strip = p_show; queue_redraw(); }
  bool get_show_strip() const { return show_strip; }

  double get_fps() const { return xsheet.is_valid() ? xsheet->get_fps() : 0.0; }
  int get_frame_count() const { return xsheet.is_valid() ? xsheet->get_frame_count() : 0; }
  int get_current_frame() const { return current_frame; }
  bool is_playing() const { return playing; }

  void play();
  void pause();
  void stop();
  void seek(int p_frame);
  Array active_cells(int p_frame = -1) const;
};

} // namespace godot
