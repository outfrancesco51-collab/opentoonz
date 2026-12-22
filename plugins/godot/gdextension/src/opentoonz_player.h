#pragma once

// Minimal native counterpart of the GDScript OpenToonzPlayer.
// Timing only: it advances a frame counter and emits frame_changed.
// It does not parse the xsheet JSON yet and does not render drawings;
// the GDScript version (addons/opentoonz/opentoonz_player.gd) is the
// reference implementation for schema v1 playback.

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/core/class_db.hpp>

namespace godot {

class OpenToonzPlayerNative : public Node2D {
  GDCLASS(OpenToonzPlayerNative, Node2D)

protected:
  static void _bind_methods();

private:
  double fps = 24.0;
  int frame_count = 0;
  int current_frame = 0;
  bool playing = false;
  bool loop = true;
  double accumulator = 0.0;

public:
  OpenToonzPlayerNative() = default;
  ~OpenToonzPlayerNative() override = default;

  void _process(double delta) override;

  void set_fps(double p_fps);
  double get_fps() const;
  void set_frame_count(int p_frame_count);
  int get_frame_count() const;
  void set_current_frame(int p_frame);
  int get_current_frame() const;
  void set_loop(bool p_loop);
  bool get_loop() const;
  bool is_playing() const;

  void play();
  void pause();
  void stop();
  void seek(int p_frame);
};

} // namespace godot
