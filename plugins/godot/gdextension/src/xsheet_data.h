#pragma once
// Pure C++ model + JSON parser for OpenToonz xsheet schema v1.
// No Godot dependency: unit-testable standalone (tests/test_xsheet_data.cpp)
// and shared by the native OpenToonzXsheet resource / OpenToonzPlayer node.
//
// Schema v1 (see ../../README.md):
//   {"schemaVersion":1,"fps":24,"frameCount":48,
//    "columns":[{"name":"A","type":"level",
//                "cells":[{"start":0,"length":12,"label":"a_001",
//                          "texture":"res://art/a_001.png"}]}]}
// "texture" (or "path") on a cell is optional; unknown fields are ignored.
#include <string>
#include <vector>

namespace opentoonz {

struct XsheetCell {
  int start = 0;
  int length = 0;
  std::string label;
  std::string texture; // optional res:// or file path, may be empty
  bool covers(int frame) const {
    return frame >= start && frame < start + length;
  }
};

struct XsheetColumn {
  std::string name;
  std::string type;
  std::vector<XsheetCell> cells;
};

struct ActiveCell {
  int column_index = -1;
  std::string column;
  std::string type;
  std::string label;
  std::string texture;
  int start = 0;
  int length = 0;
  int frame_in_cell = 0;
};

class XsheetData {
public:
  int schema_version = 0;
  double fps = 0.0;
  int frame_count = 0;
  std::vector<XsheetColumn> columns;

  bool is_valid() const {
    return schema_version == 1 && fps > 0.0 && frame_count > 0;
  }
  void clear() { *this = XsheetData(); }

  // Parse schema v1 JSON text. On failure returns false, sets *error
  // (when given) and leaves this object unchanged.
  bool parse_json(const std::string &text, std::string *error = nullptr);

  std::vector<ActiveCell> active_cells(int frame) const;
  const XsheetCell *cell_at(int column_index, int frame) const;
};

} // namespace opentoonz
