#include "opentoonz_xsheet.h"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void OpenToonzXsheet::_bind_methods() {
  ClassDB::bind_method(D_METHOD("load_from_file", "path"), &OpenToonzXsheet::load_from_file);
  ClassDB::bind_method(D_METHOD("load_from_json", "text"), &OpenToonzXsheet::load_from_json);
  ClassDB::bind_method(D_METHOD("is_valid"), &OpenToonzXsheet::is_valid);
  ClassDB::bind_method(D_METHOD("get_fps"), &OpenToonzXsheet::get_fps);
  ClassDB::bind_method(D_METHOD("get_frame_count"), &OpenToonzXsheet::get_frame_count);
  ClassDB::bind_method(D_METHOD("get_column_count"), &OpenToonzXsheet::get_column_count);
  ClassDB::bind_method(D_METHOD("get_source_path"), &OpenToonzXsheet::get_source_path);
  ClassDB::bind_method(D_METHOD("get_column_names"), &OpenToonzXsheet::get_column_names);
  ClassDB::bind_method(D_METHOD("active_cells", "frame"), &OpenToonzXsheet::active_cells);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fps", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_fps");
  ADD_PROPERTY(PropertyInfo(Variant::INT, "frame_count", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_frame_count");
  ADD_PROPERTY(PropertyInfo(Variant::INT, "column_count", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_column_count");
  ADD_PROPERTY(PropertyInfo(Variant::STRING, "source_path", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_source_path");
}

bool OpenToonzXsheet::load_from_json(const String &p_text) {
  std::string error;
  if (!data.parse_json(p_text.utf8().get_data(), &error)) {
    UtilityFunctions::push_error("OpenToonzXsheet: ", String(error.c_str()));
    return false;
  }
  emit_changed();
  return true;
}

bool OpenToonzXsheet::load_from_file(const String &p_path) {
  Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
  if (file.is_null()) {
    UtilityFunctions::push_error("OpenToonzXsheet: cannot open ", p_path);
    return false;
  }
  if (!load_from_json(file->get_as_text())) return false;
  source_path = p_path;
  return true;
}

Array OpenToonzXsheet::get_column_names() const {
  Array names;
  for (const auto &col : data.columns) names.push_back(String(col.name.c_str()));
  return names;
}

Array OpenToonzXsheet::active_cells(int p_frame) const {
  Array result;
  for (const auto &a : data.active_cells(p_frame)) {
    Dictionary d;
    d["column_index"] = a.column_index;
    d["column"] = String(a.column.c_str());
    d["type"] = String(a.type.c_str());
    d["label"] = String(a.label.c_str());
    d["texture"] = String(a.texture.c_str());
    d["start"] = a.start;
    d["length"] = a.length;
    d["frame_in_cell"] = a.frame_in_cell;
    result.push_back(d);
  }
  return result;
}
