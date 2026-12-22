// Standalone test: g++ -std=c++17 -I../src test_xsheet_data.cpp ../src/xsheet_data.cpp -o /tmp/test_xsheet && /tmp/test_xsheet ../../sample/sample_xsheet.json
#include "xsheet_data.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
int main(int argc, char **argv) {
  using namespace opentoonz;
  XsheetData d; std::string err;
  assert(!d.parse_json("not json", &err) && !err.empty());
  assert(!d.parse_json(R"({"schemaVersion":2,"fps":24,"frameCount":1,"columns":[]})", &err));
  assert(d.parse_json(R"({"schemaVersion":1,"fps":12.5,"frameCount":4,"extra":true,
    "columns":[{"name":"A","type":"level","cells":[
      {"start":0,"length":2,"label":"a_001","texture":"res://a.png"},
      {"start":2,"length":2,"label":"a_002"}]}]})", &err));
  assert(d.is_valid() && d.fps == 12.5 && d.frame_count == 4);
  auto at0 = d.active_cells(0); assert(at0.size() == 1 && at0[0].label == "a_001" && at0[0].texture == "res://a.png");
  auto at3 = d.active_cells(3); assert(at3.size() == 1 && at3[0].frame_in_cell == 1);
  assert(d.active_cells(4).empty());
  if (argc > 1) {
    std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf();
    XsheetData s; assert(s.parse_json(ss.str(), &err));
    assert(s.frame_count == 48 && s.columns.size() == 4);
    assert(s.active_cells(0).size() == 3);  // BG, A, Camera (B starts at 12)
    assert(s.active_cells(12).size() == 4);
    std::printf("sample ok: %d frames, %zu columns\n", s.frame_count, s.columns.size());
  }
  std::printf("all xsheet_data tests passed\n");
  return 0;
}
