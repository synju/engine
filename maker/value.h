// Something as in JSON: the sizes of a thing, or how a material is made. What was put in first stays first.
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace maker {

class Value {
public:
  using List = std::vector<Value>;
  using Dict = std::vector<std::pair<std::string, Value>>;

  Value() = default;                              // null
  Value(bool x) : is(x) {}
  Value(int x) : is(std::int64_t{x}) {}
  Value(std::int64_t x) : is(x) {}
  Value(double x) : is(x) {}
  Value(const char* x) : is(std::string(x)) {}
  Value(std::string x) : is(std::move(x)) {}
  Value(List x) : is(std::move(x)) {}
  Value(Dict x) : is(std::move(x)) {}
  template <class T, std::size_t N> Value(const std::array<T, N>& x) : is(List(x.begin(), x.end())) {}
  template <class T> explicit Value(const std::vector<T>& x) : is(List(x.begin(), x.end())) {}

  bool none() const { return std::holds_alternative<std::monostate>(is); }
  bool numeric() const { return std::holds_alternative<double>(is) || std::holds_alternative<std::int64_t>(is) || std::holds_alternative<bool>(is); }
  const std::string* text() const { return std::get_if<std::string>(&is); }
  const List* list() const { return std::get_if<List>(&is); }
  const Dict* dict() const { return std::get_if<Dict>(&is); }
  Dict* dict() { return std::get_if<Dict>(&is); }
  double number() const;                          // of anything that counts as one, else it complains
  bool yes() const;                               // as "if x:" sees it

  void write(std::string& out) const;
  std::string json() const { std::string out; write(out); return out; }

private:
  std::variant<std::monostate, bool, std::int64_t, double, std::string, List, Dict> is;
};

/** What has that name, or null. */
const Value* find(const Value::Dict& in, std::string_view name);
/** Under a name that is there already, or a new one at the end. */
void set(Value::Dict& in, std::string_view name, Value what);
void writeText(std::string& out, std::string_view text);
void writeNumber(std::string& out, double x);
/** Complains about what is not JSON. */
Value readJson(std::string_view text);

}  // namespace maker
