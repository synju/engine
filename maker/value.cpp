#include "value.h"

#include <simdjson.h>

#include <charconv>
#include <cmath>
#include <stdexcept>

namespace maker {

double Value::number() const {
  if (const auto* x = std::get_if<double>(&is)) return *x;
  if (const auto* x = std::get_if<std::int64_t>(&is)) return static_cast<double>(*x);
  if (const auto* x = std::get_if<bool>(&is)) return *x ? 1 : 0;
  throw std::runtime_error("not a number: " + json());
}

bool Value::yes() const {
  if (none()) return false;
  if (const auto* x = text()) return !x->empty();
  if (const auto* x = list()) return !x->empty();
  if (const auto* x = dict()) return !x->empty();
  return number() != 0;
}

void writeText(std::string& out, std::string_view text) {
  out += '"';
  for (const char c : text) {
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (static_cast<unsigned char>(c) < 0x20) {
      constexpr char HEX[] = "0123456789abcdef";
      out += "\\u00";
      out += HEX[c >> 4 & 15];
      out += HEX[c & 15];
    } else out += c;
  }
  out += '"';
}

void writeNumber(std::string& out, double x) {
  if (!std::isfinite(x)) { out += std::isnan(x) ? "NaN" : x > 0 ? "Infinity" : "-Infinity"; return; }      // as Python writes and reads them
  char text[40];
  const auto end = std::to_chars(text, text + sizeof text, x).ptr;        // the shortest that reads back as the same
  const std::string_view made(text, static_cast<std::size_t>(end - text));
  out += made;
  if (made.find_first_of(".e") == std::string_view::npos) out += ".0";
}

void Value::write(std::string& out) const {
  if (none()) out += "null";
  else if (const auto* b = std::get_if<bool>(&is)) out += *b ? "true" : "false";
  else if (const auto* i = std::get_if<std::int64_t>(&is)) out += std::to_string(*i);
  else if (const auto* d = std::get_if<double>(&is)) writeNumber(out, *d);
  else if (const auto* t = text()) writeText(out, *t);
  else if (const auto* l = list()) {
    out += '[';
    for (std::size_t n = 0; n < l->size(); n++) { if (n) out += ", "; (*l)[n].write(out); }
    out += ']';
  } else if (const auto* m = dict()) {
    out += '{';
    for (std::size_t n = 0; n < m->size(); n++) {
      if (n) out += ", ";
      writeText(out, (*m)[n].first);
      out += ": ";
      (*m)[n].second.write(out);
    }
    out += '}';
  }
}

const Value* find(const Value::Dict& in, std::string_view name) {
  for (const auto& [key, one] : in) if (key == name) return &one;
  return nullptr;
}

void set(Value::Dict& in, std::string_view name, Value what) {
  for (auto& [key, one] : in) if (key == name) { one = std::move(what); return; }
  in.emplace_back(std::string(name), std::move(what));
}

namespace {

Value of(simdjson::dom::element one) {
  using Is = simdjson::dom::element_type;
  switch (one.type()) {
    case Is::ARRAY: {
      Value::List out;
      for (const auto each : simdjson::dom::array(one)) out.push_back(of(each));
      return out;
    }
    case Is::OBJECT: {
      Value::Dict out;
      for (const auto each : simdjson::dom::object(one)) out.emplace_back(std::string(each.key), of(each.value));
      return out;
    }
    case Is::INT64: return std::int64_t(one);
    case Is::UINT64: return static_cast<double>(std::uint64_t(one));
    case Is::DOUBLE: return double(one);
    case Is::STRING: return std::string(std::string_view(one));
    case Is::BOOL: return bool(one);
    default: return {};
  }
}

}  // namespace

Value readJson(std::string_view text) {
  simdjson::dom::parser parser;
  return of(parser.parse(simdjson::padded_string(text)));
}

}  // namespace maker
