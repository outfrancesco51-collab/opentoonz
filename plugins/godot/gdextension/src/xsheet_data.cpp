#include "xsheet_data.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <utility>

namespace opentoonz {
namespace {

// Minimal JSON value + recursive-descent parser (objects, arrays, strings
// with escapes/\u, numbers, true/false/null). Enough for schema v1 and
// tolerant of unknown extra fields, which are parsed then ignored.
struct Json {
  enum Type { Null, Bool, Number, String, Array, Object } type = Null;
  bool boolean = false;
  double number = 0.0;
  std::string str;
  std::vector<Json> array;
  std::map<std::string, Json> object;
  const Json *find(const char *key) const {
    if (type != Object) return nullptr;
    auto it = object.find(key);
    return it == object.end() ? nullptr : &it->second;
  }
};

struct Parser {
  const char *p;
  const char *end;
  std::string error;
  explicit Parser(const std::string &s) : p(s.data()), end(s.data() + s.size()) {}

  void ws() { while (p < end && std::isspace((unsigned char)*p)) ++p; }
  bool fail(const char *msg) { error = msg; return false; }

  bool parse_value(Json &out, int depth) {
    if (depth > 64) return fail("JSON nested too deep");
    ws();
    if (p >= end) return fail("unexpected end of JSON");
    switch (*p) {
    case '{': return parse_object(out, depth);
    case '[': return parse_array(out, depth);
    case '"': out.type = Json::String; return parse_string(out.str);
    case 't': return literal("true", Json::Bool, true, out);
    case 'f': return literal("false", Json::Bool, false, out);
    case 'n': return literal("null", Json::Null, false, out);
    default: return parse_number(out);
    }
  }
  bool literal(const char *word, Json::Type t, bool b, Json &out) {
    size_t n = std::char_traits<char>::length(word);
    if ((size_t)(end - p) < n || std::string(p, p + n) != word)
      return fail("invalid JSON literal");
    p += n; out.type = t; out.boolean = b; return true;
  }
  bool parse_number(Json &out) {
    char *stop = nullptr;
    out.number = std::strtod(p, &stop);
    if (stop == p) return fail("invalid JSON number");
    p = stop; out.type = Json::Number; return true;
  }
  static void append_utf8(std::string &s, unsigned cp) {
    if (cp < 0x80) s += (char)cp;
    else if (cp < 0x800) { s += (char)(0xC0 | (cp >> 6)); s += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { s += (char)(0xE0 | (cp >> 12)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
    else { s += (char)(0xF0 | (cp >> 18)); s += (char)(0x80 | ((cp >> 12) & 0x3F)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
  }
  bool hex4(unsigned &cp) {
    if (end - p < 4) return fail("bad \\u escape");
    cp = 0;
    for (int i = 0; i < 4; ++i) {
      char c = *p++; cp <<= 4;
      if (c >= '0' && c <= '9') cp |= (unsigned)(c - '0');
      else if (c >= 'a' && c <= 'f') cp |= (unsigned)(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') cp |= (unsigned)(c - 'A' + 10);
      else return fail("bad \\u escape");
    }
    return true;
  }
  bool parse_string(std::string &out) {
    if (*p != '"') return fail("expected string");
    ++p; out.clear();
    while (p < end && *p != '"') {
      char c = *p++;
      if (c != '\\') { out += c; continue; }
      if (p >= end) return fail("unterminated string");
      switch (*p++) {
      case '"': out += '"'; break;
      case '\\': out += '\\'; break;
      case '/': out += '/'; break;
      case 'b': out += '\b'; break;
      case 'f': out += '\f'; break;
      case 'n': out += '\n'; break;
      case 'r': out += '\r'; break;
      case 't': out += '\t'; break;
      case 'u': {
        unsigned cp; if (!hex4(cp)) return false;
        if (cp >= 0xD800 && cp <= 0xDBFF && end - p >= 6 && p[0] == '\\' && p[1] == 'u') {
          p += 2; unsigned lo; if (!hex4(lo)) return false;
          if (lo >= 0xDC00 && lo <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
        }
        append_utf8(out, cp); break;
      }
      default: return fail("bad string escape");
      }
    }
    if (p >= end) return fail("unterminated string");
    ++p; return true;
  }
  bool parse_array(Json &out, int depth) {
    out.type = Json::Array; ++p; ws();
    if (p < end && *p == ']') { ++p; return true; }
    while (true) {
      Json v; if (!parse_value(v, depth + 1)) return false;
      out.array.push_back(std::move(v)); ws();
      if (p < end && *p == ',') { ++p; continue; }
      if (p < end && *p == ']') { ++p; return true; }
      return fail("expected ',' or ']' in array");
    }
  }
  bool parse_object(Json &out, int depth) {
    out.type = Json::Object; ++p; ws();
    if (p < end && *p == '}') { ++p; return true; }
    while (true) {
      ws(); std::string key;
      if (p >= end || *p != '"' || !parse_string(key)) return fail("expected object key");
      ws();
      if (p >= end || *p != ':') return fail("expected ':' in object");
      ++p; Json v;
      if (!parse_value(v, depth + 1)) return false;
      out.object[std::move(key)] = std::move(v); ws();
      if (p < end && *p == ',') { ++p; continue; }
      if (p < end && *p == '}') { ++p; return true; }
      return fail("expected ',' or '}' in object");
    }
  }
};

double num_or(const Json *j, double fallback) {
  return (j && j->type == Json::Number) ? j->number : fallback;
}
std::string str_or(const Json *j, const char *fallback = "") {
  return (j && j->type == Json::String) ? j->str : std::string(fallback);
}
} // namespace

bool XsheetData::parse_json(const std::string &text, std::string *error) {
  Parser parser(text);
  Json root;
  if (!parser.parse_value(root, 0)) {
    if (error) *error = parser.error;
    return false;
  }
  parser.ws();
  if (parser.p != parser.end) {
    if (error) *error = "trailing data after JSON";
    return false;
  }
  XsheetData next;
  next.schema_version = (int)std::lround(num_or(root.find("schemaVersion"), 0));
  next.fps = num_or(root.find("fps"), 0.0);
  next.frame_count = (int)std::lround(num_or(root.find("frameCount"), 0));
  const Json *cols = root.find("columns");
  if (cols && cols->type == Json::Array) {
    for (const Json &cj : cols->array) {
      if (cj.type != Json::Object) continue;
      XsheetColumn col;
      col.name = str_or(cj.find("name"));
      col.type = str_or(cj.find("type"));
      const Json *cells = cj.find("cells");
      if (cells && cells->type == Json::Array) {
        for (const Json &cellj : cells->array) {
          if (cellj.type != Json::Object) continue;
          XsheetCell cell;
          cell.start = (int)std::lround(num_or(cellj.find("start"), 0));
          cell.length = (int)std::lround(num_or(cellj.find("length"), 0));
          cell.label = str_or(cellj.find("label"));
          cell.texture = str_or(cellj.find("texture"));
          if (cell.texture.empty()) cell.texture = str_or(cellj.find("path"));
          if (cell.length > 0 && cell.start >= 0) col.cells.push_back(cell);
        }
      }
      next.columns.push_back(std::move(col));
    }
  }
  if (!next.is_valid() || !cols || cols->type != Json::Array) {
    if (error) *error = "not schema v1 (need schemaVersion=1, fps>0, frameCount>0, columns[])";
    return false;
  }
  *this = std::move(next);
  return true;
}

const XsheetCell *XsheetData::cell_at(int column_index, int frame) const {
  if (column_index < 0 || column_index >= (int)columns.size()) return nullptr;
  for (const XsheetCell &cell : columns[column_index].cells)
    if (cell.covers(frame)) return &cell;
  return nullptr;
}

std::vector<ActiveCell> XsheetData::active_cells(int frame) const {
  std::vector<ActiveCell> out;
  for (int i = 0; i < (int)columns.size(); ++i) {
    const XsheetCell *cell = cell_at(i, frame);
    if (!cell) continue;
    ActiveCell a;
    a.column_index = i; a.column = columns[i].name; a.type = columns[i].type;
    a.label = cell->label; a.texture = cell->texture;
    a.start = cell->start; a.length = cell->length;
    a.frame_in_cell = frame - cell->start;
    out.push_back(std::move(a));
  }
  return out;
}

} // namespace opentoonz
