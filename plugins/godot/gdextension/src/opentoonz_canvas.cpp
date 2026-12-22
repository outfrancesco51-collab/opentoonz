#include "opentoonz_canvas.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>

#include <cmath>

using namespace godot;

void OpenToonzCanvasNative::_bind_methods() {
  ClassDB::bind_method(D_METHOD("set_canvas_size", "canvas_size"),
                       &OpenToonzCanvasNative::set_canvas_size);
  ClassDB::bind_method(D_METHOD("get_canvas_size"),
                       &OpenToonzCanvasNative::get_canvas_size);
  ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "canvas_size"),
               "set_canvas_size", "get_canvas_size");

  ClassDB::bind_method(D_METHOD("set_checker_size", "checker_size"),
                       &OpenToonzCanvasNative::set_checker_size);
  ClassDB::bind_method(D_METHOD("get_checker_size"),
                       &OpenToonzCanvasNative::get_checker_size);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "checker_size"),
               "set_checker_size", "get_checker_size");

  ClassDB::bind_method(D_METHOD("is_stub"),
                       &OpenToonzCanvasNative::is_stub);
}

void OpenToonzCanvasNative::_draw() {
  if (checker_size <= 0.0) return;
  const Color light(0.92f, 0.92f, 0.92f);
  const Color dark(0.78f, 0.78f, 0.78f);
  const int cols =
      static_cast<int>(std::ceil(canvas_size.x / checker_size));
  const int rows =
      static_cast<int>(std::ceil(canvas_size.y / checker_size));
  for (int row = 0; row < rows; ++row) {
    for (int col = 0; col < cols; ++col) {
      const Rect2 rect(
          Vector2(static_cast<float>(col * checker_size),
                  static_cast<float>(row * checker_size)),
          Vector2(static_cast<float>(checker_size),
                  static_cast<float>(checker_size)));
      draw_rect(rect, ((row + col) % 2 == 0) ? light : dark);
    }
  }
  draw_rect(Rect2(Vector2(0.0f, 0.0f), canvas_size),
            Color(0.25f, 0.25f, 0.28f), false, 2.0f);
}

void OpenToonzCanvasNative::set_canvas_size(const Vector2 &p_size) {
  canvas_size = p_size;
  queue_redraw();
}
Vector2 OpenToonzCanvasNative::get_canvas_size() const { return canvas_size; }

void OpenToonzCanvasNative::set_checker_size(double p_size) {
  checker_size = p_size;
  queue_redraw();
}
double OpenToonzCanvasNative::get_checker_size() const { return checker_size; }

bool OpenToonzCanvasNative::is_stub() const { return true; }
