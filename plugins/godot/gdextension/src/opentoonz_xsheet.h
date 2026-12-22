#pragma once
// OpenToonzXsheet: native Resource holding parsed xsheet schema v1 data.
// Create it in code (OpenToonzXsheet.new(), load_from_file(...)) or assign
// one to OpenToonzPlayer.xsheet in the inspector.
#include "xsheet_data.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {

class OpenToonzXsheet : public Resource {
  GDCLASS(OpenToonzXsheet, Resource)

protected:
  static void _bind_methods();

private:
  opentoonz::XsheetData data;
  String source_path;

public:
  OpenToonzXsheet() = default;

  bool load_from_file(const String &p_path);
  bool load_from_json(const String &p_text);
  bool is_valid() const { return data.is_valid(); }

  double get_fps() const { return data.fps; }
  int get_frame_count() const { return data.frame_count; }
  int get_column_count() const { return (int)data.columns.size(); }
  String get_source_path() const { return source_path; }
  Array get_column_names() const;
  // Array of Dictionary {column_index,column,type,label,texture,start,length,frame_in_cell}
  Array active_cells(int p_frame) const;

  const opentoonz::XsheetData &get_data() const { return data; }
};

} // namespace godot
