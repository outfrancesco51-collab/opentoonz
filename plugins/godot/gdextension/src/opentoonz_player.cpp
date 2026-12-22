#include "opentoonz_player.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void OpenToonzPlayerNative::_bind_methods() {
  ClassDB::bind_method(D_METHOD("set_fps", "fps"),
                       &OpenToonzPlayerNative::set_fps);
  ClassDB::bind_method(D_METHOD("get_fps"), &OpenToonzPlayerNative::get_fps);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fps"), "set_fps", "get_fps");

  ClassDB::bind_method(D_METHOD("set_frame_count", "frame_count"),
                       &OpenToonzPlayerNative::set_frame_count);
  ClassDB::bind_method(D_METHOD("get_frame_count"),
                       &OpenToonzPlayerNative::get_frame_count);
  ADD_PROPERTY(PropertyInfo(Variant::INT, "frame_count"), "set_frame_count",
               "get_frame_count");

  ClassDB::bind_method(D_METHOD("set_current_frame", "frame"),
                       &OpenToonzPlayerNative::set_current_frame);
  ClassDB::bind_method(D_METHOD("get_current_frame"),
                       &OpenToonzPlayerNative::get_current_frame);
  ADD_PROPERTY(PropertyInfo(Variant::INT, "current_frame"),
               "set_current_frame", "get_current_frame");

  ClassDB::bind_method(D_METHOD("set_loop", "loop"),
                       &OpenToonzPlayerNative::set_loop);
  ClassDB::bind_method(D_METHOD("get_loop"),
                       &OpenToonzPlayerNative::get_loop);
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");

  ClassDB::bind_method(D_METHOD("is_playing"),
                       &OpenToonzPlayerNative::is_playing);
  ClassDB::bind_method(D_METHOD("play"), &OpenToonzPlayerNative::play);
  ClassDB::bind_method(D_METHOD("pause"), &OpenToonzPlayerNative::pause);
  ClassDB::bind_method(D_METHOD("stop"), &OpenToonzPlayerNative::stop);
  ClassDB::bind_method(D_METHOD("seek", "frame"),
                       &OpenToonzPlayerNative::seek);

  ADD_SIGNAL(MethodInfo("frame_changed",
                        PropertyInfo(Variant::INT, "frame")));
}

void OpenToonzPlayerNative::_process(double delta) {
  if (!playing || frame_count <= 0 || fps <= 0.0) return;
  accumulator += delta;
  const double frame_duration = 1.0 / fps;
  while (accumulator >= frame_duration) {
    accumulator -= frame_duration;
    if (current_frame + 1 >= frame_count) {
      if (loop) {
        seek(0);
      } else {
        pause();
        return;
      }
    } else {
      seek(current_frame + 1);
    }
  }
}

void OpenToonzPlayerNative::set_fps(double p_fps) { fps = p_fps; }
double OpenToonzPlayerNative::get_fps() const { return fps; }

void OpenToonzPlayerNative::set_frame_count(int p_frame_count) {
  frame_count = p_frame_count < 0 ? 0 : p_frame_count;
  if (frame_count > 0 && current_frame >= frame_count)
    seek(frame_count - 1);
}
int OpenToonzPlayerNative::get_frame_count() const { return frame_count; }

void OpenToonzPlayerNative::set_current_frame(int p_frame) { seek(p_frame); }
int OpenToonzPlayerNative::get_current_frame() const { return current_frame; }

void OpenToonzPlayerNative::set_loop(bool p_loop) { loop = p_loop; }
bool OpenToonzPlayerNative::get_loop() const { return loop; }
bool OpenToonzPlayerNative::is_playing() const { return playing; }

void OpenToonzPlayerNative::play() {
  if (frame_count > 0) playing = true;
}

void OpenToonzPlayerNative::pause() { playing = false; }

void OpenToonzPlayerNative::stop() {
  playing = false;
  seek(0);
}

void OpenToonzPlayerNative::seek(int p_frame) {
  if (frame_count <= 0) return;
  const int clamped = UtilityFunctions::clampi(p_frame, 0, frame_count - 1);
  if (clamped == current_frame) return;
  current_frame = clamped;
  emit_signal("frame_changed", current_frame);
  queue_redraw();
}
