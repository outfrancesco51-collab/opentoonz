#pragma once

// Native placeholder canvas (honest stub, mirrors the GDScript
// OpenToonzCanvas): draws a checkerboard + border only. No brush
// engine, no level rendering, no stroke capture yet.

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace godot {

class OpenToonzCanvasNative : public Node2D {
  GDCLASS(OpenToonzCanvasNative, Node2D)

protected:
  static void _bind_methods();

private:
  Vector2 canvas_size = Vector2(640.0f, 360.0f);
  double checker_size = 32.0;

public:
  OpenToonzCanvasNative() = default;
  ~OpenToonzCanvasNative() override = default;

  void _draw() override;

  void set_canvas_size(const Vector2 &p_size);
  Vector2 get_canvas_size() const;
  void set_checker_size(double p_size);
  double get_checker_size() const;
  // Always true for now, so callers can detect the stub honestly.
  bool is_stub() const;
};

} // namespace godot
