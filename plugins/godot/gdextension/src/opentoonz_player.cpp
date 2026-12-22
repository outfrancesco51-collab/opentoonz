#include "opentoonz_player.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void OpenToonzPlayer::_bind_methods() {
  ClassDB::bind_method(D_METHOD("load_xsheet", "path"), &OpenToonzPlayer::load_xsheet);
  ClassDB::bind_method(D_METHOD("set_xsheet", "xsheet"), &OpenToonzPlayer::set_xsheet);
  ClassDB::bind_method(D_METHOD("get_xsheet"), &OpenToonzPlayer::get_xsheet);
  ClassDB::bind_method(D_METHOD("set_xsheet_path", "path"), &OpenToonzPlayer::set_xsheet_path);
  ClassDB::bind_method(D_METHOD("get_xsheet_path"), &OpenToonzPlayer::get_xsheet_path);
  ClassDB::bind_method(D_METHOD("set_texture_base_path", "path"), &OpenToonzPlayer::set_texture_base_path);
  ClassDB::bind_method(D_METHOD("get_texture_base_path"), &OpenToonzPlayer::get_texture_base_path);
  ClassDB::bind_method(D_METHOD("set_loop", "loop"), &OpenToonzPlayer::set_loop);
  ClassDB::bind_method(D_METHOD("get_loop"), &OpenToonzPlayer::get_loop);
  ClassDB::bind_method(D_METHOD("set_autoplay", "autoplay"), &OpenToonzPlayer::set_autoplay);
  ClassDB::bind_method(D_METHOD("get_autoplay"), &OpenToonzPlayer::get_autoplay);
  ClassDB::bind_method(D_METHOD("set_playback_speed", "speed"), &OpenToonzPlayer::set_playback_speed);
  ClassDB::bind_method(D_METHOD("get_playback_speed"), &OpenToonzPlayer::get_playback_speed);
  ClassDB::bind_method(D_METHOD("set_cell_size", "size"), &OpenToonzPlayer::set_cell_size);
  ClassDB::bind_method(D_METHOD("get_cell_size"), &OpenToonzPlayer::get_cell_size);
  ClassDB::bind_method(D_METHOD("set_show_labels", "show"), &OpenToonzPlayer::set_show_labels);
  ClassDB::bind_method(D_METHOD("get_show_labels"), &OpenToonzPlayer::get_show_labels);
  ClassDB::bind_method(D_METHOD("set_show_strip", "show"), &OpenToonzPlayer::set_show_strip);
  ClassDB::bind_method(D_METHOD("get_show_strip"), &OpenToonzPlayer::get_show_strip);
  ClassDB::bind_method(D_METHOD("get_fps"), &OpenToonzPlayer::get_fps);
  ClassDB::bind_method(D_METHOD("get_frame_count"), &OpenToonzPlayer::get_frame_count);
  ClassDB::bind_method(D_METHOD("get_current_frame"), &OpenToonzPlayer::get_current_frame);
  ClassDB::bind_method(D_METHOD("is_playing"), &OpenToonzPlayer::is_playing);
  ClassDB::bind_method(D_METHOD("play"), &OpenToonzPlayer::play);
  ClassDB::bind_method(D_METHOD("pause"), &OpenToonzPlayer::pause);
  ClassDB::bind_method(D_METHOD("stop"), &OpenToonzPlayer::stop);
  ClassDB::bind_method(D_METHOD("seek", "frame"), &OpenToonzPlayer::seek);
  ClassDB::bind_method(D_METHOD("active_cells", "frame"), &OpenToonzPlayer::active_cells, DEFVAL(-1));

  ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "xsheet", PROPERTY_HINT_RESOURCE_TYPE, "OpenToonzXsheet"), "set_xsheet", "get_xsheet");
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "xsheet_path", PROPERTY_HINT_FILE, "*.json"), "set_xsheet_path", "get_xsheet_path");
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "texture_base_path", PROPERTY_HINT_DIR), "set_texture_base_path", "get_texture_base_path");
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "autoplay"), "set_autoplay", "get_autoplay");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "playback_speed", PROPERTY_HINT_RANGE, "0.05,8,0.05"), "set_playback_speed", "get_playback_speed");
  ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "cell_size"), "set_cell_size", "get_cell_size");
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "show_labels"), "set_show_labels", "get_show_labels");
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "show_strip"), "set_show_strip", "get_show_strip");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fps", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_fps");
  ADD_PROPERTY(PropertyInfo(Variant::INT, "frame_count", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_frame_count");
  ADD_PROPERTY(PropertyInfo(Variant::INT, "current_frame", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_current_frame");
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "playing", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "is_playing");

  ADD_SIGNAL(MethodInfo("frame_changed", PropertyInfo(Variant::INT, "frame")));
  ADD_SIGNAL(MethodInfo("finished"));
  ADD_SIGNAL(MethodInfo("looped"));
  ADD_SIGNAL(MethodInfo("xsheet_loaded", PropertyInfo(Variant::INT, "frame_count"),
                        PropertyInfo(Variant::INT, "column_count")));
}

void OpenToonzPlayer::_ready() {
  if (xsheet.is_null() && !xsheet_path.is_empty()) load_xsheet(xsheet_path);
  if (autoplay) play();
}

bool OpenToonzPlayer::load_xsheet(const String &p_path) {
  Ref<OpenToonzXsheet> loaded;
  loaded.instantiate();
  if (!loaded->load_from_file(p_path)) return false;
  xsheet_path = p_path;
  set_xsheet(loaded);
  return true;
}

void OpenToonzPlayer::set_xsheet_path(const String &p_path) {
  xsheet_path = p_path;
  if (!p_path.is_empty() && is_inside_tree()) load_xsheet(p_path);
}

void OpenToonzPlayer::set_xsheet(const Ref<OpenToonzXsheet> &p_xsheet) {
  xsheet = p_xsheet;
  texture_cache.clear();
  accumulator = 0.0;
  set_frame(0, false);
  if (xsheet.is_valid() && xsheet->is_valid()) {
    emit_signal("xsheet_loaded", xsheet->get_frame_count(), xsheet->get_column_count());
    emit_signal("frame_changed", current_frame);
  }
  queue_redraw();
}

void OpenToonzPlayer::set_frame(int p_frame, bool p_emit) {
  int count = get_frame_count();
  int clamped = count > 0 ? UtilityFunctions::clampi(p_frame, 0, count - 1) : 0;
  bool changed = clamped != current_frame;
  current_frame = clamped;
  if (changed && p_emit) emit_signal("frame_changed", current_frame);
  queue_redraw();
}

void OpenToonzPlayer::play() {
  if (get_frame_count() > 0) {
    if (!loop && current_frame >= get_frame_count() - 1) set_frame(0, true);
    playing = true;
    set_process(true);
  }
}
void OpenToonzPlayer::pause() { playing = false; }
void OpenToonzPlayer::stop() { playing = false; accumulator = 0.0; set_frame(0, true); }
void OpenToonzPlayer::seek(int p_frame) { accumulator = 0.0; set_frame(p_frame, true); }

void OpenToonzPlayer::_process(double delta) {
  if (!playing || get_frame_count() <= 0 || get_fps() <= 0.0) return;
  accumulator += delta * playback_speed;
  const double frame_duration = 1.0 / get_fps();
  while (accumulator >= frame_duration) {
    accumulator -= frame_duration;
    if (current_frame + 1 >= get_frame_count()) {
      if (loop) {
        set_frame(0, true);
        emit_signal("looped");
      } else {
        playing = false;
        emit_signal("finished");
        return;
      }
    } else {
      set_frame(current_frame + 1, true);
    }
  }
}

Array OpenToonzPlayer::active_cells(int p_frame) const {
  if (xsheet.is_null()) return Array();
  return xsheet->active_cells(p_frame < 0 ? current_frame : p_frame);
}

Ref<Texture2D> OpenToonzPlayer::texture_for(const opentoonz::ActiveCell &cell) {
  std::string path = cell.texture;
  if (path.empty() && !texture_base_path.is_empty() && !cell.label.empty()) {
    String base = texture_base_path;
    if (!base.ends_with("/")) base += "/";
    path = (base + String(cell.label.c_str()) + ".png").utf8().get_data();
  }
  if (path.empty()) return Ref<Texture2D>();
  auto it = texture_cache.find(path);
  if (it != texture_cache.end()) return it->second;
  Ref<Texture2D> tex;
  ResourceLoader *loader = ResourceLoader::get_singleton();
  if (loader && loader->exists(String(path.c_str()))) {
    tex = loader->load(String(path.c_str()));
  }
  texture_cache[path] = tex; // cache misses too: no per-frame disk hits
  return tex;
}

void OpenToonzPlayer::_draw() {
  if (xsheet.is_null() || !xsheet->is_valid()) {
    draw_rect(Rect2(Vector2(), cell_size), Color(0.12f, 0.12f, 0.14f, 0.9f));
    draw_rect(Rect2(Vector2(), cell_size), Color(0.4f, 0.4f, 0.45f), false, 2.0f);
    return;
  }
  const opentoonz::XsheetData &data = xsheet->get_data();
  Ref<Font> font = ThemeDB::get_singleton()->get_fallback_font();
  // Layers: first column at the back, later columns on top.
  for (const auto &cell : data.active_cells(current_frame)) {
    Ref<Texture2D> tex = texture_for(cell);
    if (tex.is_valid()) {
      draw_texture_rect(tex, Rect2(Vector2(), cell_size), false);
    } else {
      float hue = 0.08f * (float)(cell.column_index % 8);
      draw_rect(Rect2(Vector2(), cell_size),
                Color::from_hsv(hue, 0.45f, 0.75f, 0.28f));
      draw_rect(Rect2(Vector2(), cell_size), Color(1, 1, 1, 0.35f), false, 1.0f);
      if (show_labels && font.is_valid()) {
        String text = String(cell.column.c_str()) + ": " + String(cell.label.c_str());
        draw_string(font, Vector2(10.0f, 22.0f + 20.0f * (float)cell.column_index),
                    text, HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 16, Color(1, 1, 1, 0.9f));
      }
    }
  }
  if (!show_strip) return;
  const float row_h = 22.0f;
  float y0 = cell_size.y + 8.0f;
  for (int i = 0; i < (int)data.columns.size(); ++i) {
    float y = y0 + row_h * (float)i;
    draw_rect(Rect2(0.0f, y, cell_size.x, row_h - 2.0f), Color(0.16f, 0.16f, 0.18f, 0.9f));
    const opentoonz::XsheetCell *cell = data.cell_at(i, current_frame);
    String label = String(data.columns[i].name.c_str());
    if (cell) {
      draw_rect(Rect2(0.0f, y, cell_size.x, row_h - 2.0f), Color(0.20f, 0.45f, 0.75f, 0.9f));
      label += "  " + String(cell->label.c_str());
    }
    if (font.is_valid())
      draw_string(font, Vector2(6.0f, y + row_h * 0.68f), label,
                  HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 13, Color(1, 1, 1));
  }
  if (font.is_valid()) {
    String info = "frame " + String::num_int64(current_frame) + " / " +
                  String::num_int64(get_frame_count()) + " @ " +
                  String::num(get_fps(), 2) + " fps";
    draw_string(font, Vector2(0.0f, y0 + row_h * (float)data.columns.size() + 18.0f),
                info, HORIZONTAL_ALIGNMENT_LEFT, -1.0f, 13, Color(0.85f, 0.85f, 0.85f));
  }
}
