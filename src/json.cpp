#include "pluginkit/json.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace pluginkit
{
namespace json
{

namespace
{

/// 最大嵌套深度（防止恶意输入导致栈溢出）
/// Maximum nesting depth (prevents stack overflow from malicious input)
constexpr int kMaxDepth = 256;

void appendUtf8(std::string & out, std::uint32_t code_point)
{
  if (code_point < 0x80) {
    out.push_back(static_cast<char>(code_point));
  } else if (code_point < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
    out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
  } else if (code_point < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
    out.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (code_point >> 18)));
    out.push_back(static_cast<char>(0x80 | ((code_point >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
  }
}

/// 递归下降解析器
/// Recursive-descent parser
class Parser
{
public:
  explicit Parser(std::string_view text)
  : text_(text) {}

  Value parseDocument()
  {
    // 容忍 UTF-8 BOM
    // Tolerate a UTF-8 BOM
    if (text_.size() >= 3 &&
      static_cast<unsigned char>(text_[0]) == 0xEF &&
      static_cast<unsigned char>(text_[1]) == 0xBB &&
      static_cast<unsigned char>(text_[2]) == 0xBF)
    {
      pos_ = 3;
    }
    skipWhitespace();
    Value value = parseValue(0);
    skipWhitespace();
    if (pos_ != text_.size()) {
      fail("trailing content after top-level value");
    }
    return value;
  }

private:
  Value parseValue(int depth)
  {
    if (depth >= kMaxDepth) {
      fail("nesting depth exceeds limit " + std::to_string(kMaxDepth));
    }
    if (pos_ >= text_.size()) {
      fail("unexpected end of input, expected a value");
    }
    switch (text_[pos_]) {
      case '{':
        return parseObject(depth);
      case '[':
        return parseArray(depth);
      case '"':
        return Value(parseString());
      case 't':
        expectLiteral("true");
        return Value(true);
      case 'f':
        expectLiteral("false");
        return Value(false);
      case 'n':
        expectLiteral("null");
        return Value(nullptr);
      default:
        if (text_[pos_] == '-' || isDigit(text_[pos_])) {
          return parseNumber();
        }
        fail(std::string("invalid value start character '") + text_[pos_] + "'");
    }
  }

  Value parseObject(int depth)
  {
    ++pos_;  // 跳过 '{' / skip '{'
    Value::Object object;
    skipWhitespace();
    if (peek() == '}') {
      ++pos_;
      return Value(std::move(object));
    }
    while (true) {
      skipWhitespace();
      if (peek() != '"') {
        fail("expected object key (string)");
      }
      std::string key = parseString();
      skipWhitespace();
      if (peek() != ':') {
        fail("expected ':'");
      }
      ++pos_;
      skipWhitespace();
      Value value = parseValue(depth + 1);
      if (object.find(key) != object.end()) {
        fail("duplicate key in object: \"" + key + "\"");
      }
      object.emplace(std::move(key), std::move(value));
      skipWhitespace();
      if (peek() == ',') {
        ++pos_;
        skipWhitespace();
        if (peek() == '}') {
          fail("trailing comma in object");
        }
        continue;
      }
      if (peek() == '}') {
        ++pos_;
        break;
      }
      fail("expected ',' or '}'");
    }
    return Value(std::move(object));
  }

  Value parseArray(int depth)
  {
    ++pos_;  // 跳过 '[' / skip '['
    Value::Array array;
    skipWhitespace();
    if (peek() == ']') {
      ++pos_;
      return Value(std::move(array));
    }
    while (true) {
      skipWhitespace();
      array.push_back(parseValue(depth + 1));
      skipWhitespace();
      if (peek() == ',') {
        ++pos_;
        skipWhitespace();
        if (peek() == ']') {
          fail("trailing comma in array");
        }
        continue;
      }
      if (peek() == ']') {
        ++pos_;
        break;
      }
      fail("expected ',' or ']'");
    }
    return Value(std::move(array));
  }

  /// 调用者保证当前字符为 '"'
  /// The caller guarantees the current character is '"'
  std::string parseString()
  {
    ++pos_;  // 跳过开引号 / skip the opening quote
    std::string out;
    while (true) {
      if (pos_ >= text_.size()) {
        fail("unterminated string");
      }
      const unsigned char ch = static_cast<unsigned char>(text_[pos_]);
      if (ch == '"') {
        ++pos_;
        return out;
      }
      if (ch == '\\') {
        ++pos_;
        parseEscape(out);
        continue;
      }
      if (ch < 0x20) {
        fail("unescaped control character in string");
      }
      out.push_back(static_cast<char>(ch));
      ++pos_;
    }
  }

  void parseEscape(std::string & out)
  {
    if (pos_ >= text_.size()) {
      fail("incomplete escape sequence");
    }
    const char ch = text_[pos_++];
    switch (ch) {
      case '"':
        out.push_back('"');
        return;
      case '\\':
        out.push_back('\\');
        return;
      case '/':
        out.push_back('/');
        return;
      case 'b':
        out.push_back('\b');
        return;
      case 'f':
        out.push_back('\f');
        return;
      case 'n':
        out.push_back('\n');
        return;
      case 'r':
        out.push_back('\r');
        return;
      case 't':
        out.push_back('\t');
        return;
      case 'u':
        appendUtf8(out, parseUnicodeCodePoint());
        return;
      default:
        fail(std::string("invalid escape character '\\") + ch + "'");
    }
  }

  /// 解析 \uXXXX（含 UTF-16 代理对合成）
  /// Parse \uXXXX (including UTF-16 surrogate-pair composition)
  std::uint32_t parseUnicodeCodePoint()
  {
    const std::uint32_t first = parseHex4();
    if (first >= 0xDC00 && first <= 0xDFFF) {
      fail("lone UTF-16 low surrogate");
    }
    if (first < 0xD800 || first > 0xDBFF) {
      return first;
    }
    // 高位代理：必须紧跟低位代理
    // High surrogate: must be immediately followed by a low surrogate
    if (pos_ + 1 >= text_.size() || text_[pos_] != '\\' || text_[pos_ + 1] != 'u') {
      fail("missing low surrogate after UTF-16 high surrogate");
    }
    pos_ += 2;
    const std::uint32_t second = parseHex4();
    if (second < 0xDC00 || second > 0xDFFF) {
      fail("invalid UTF-16 low surrogate");
    }
    return 0x10000 + ((first - 0xD800) << 10) + (second - 0xDC00);
  }

  std::uint32_t parseHex4()
  {
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
      if (pos_ >= text_.size()) {
        fail("incomplete \\u escape");
      }
      const char ch = text_[pos_++];
      value <<= 4;
      if (ch >= '0' && ch <= '9') {
        value |= static_cast<std::uint32_t>(ch - '0');
      } else if (ch >= 'a' && ch <= 'f') {
        value |= static_cast<std::uint32_t>(ch - 'a' + 10);
      } else if (ch >= 'A' && ch <= 'F') {
        value |= static_cast<std::uint32_t>(ch - 'A' + 10);
      } else {
        fail("non-hex character in \\u escape");
      }
    }
    return value;
  }

  Value parseNumber()
  {
    const std::size_t start = pos_;
    if (peek() == '-') {
      ++pos_;
    }
    if (pos_ >= text_.size() || !isDigit(text_[pos_])) {
      fail("malformed number");
    }
    // 整数部分（禁止前导零）
    // Integer part (leading zeros forbidden)
    if (text_[pos_] == '0') {
      ++pos_;
      if (pos_ < text_.size() && isDigit(text_[pos_])) {
        fail("leading zeros are not allowed in numbers");
      }
    } else {
      while (pos_ < text_.size() && isDigit(text_[pos_])) {
        ++pos_;
      }
    }
    bool is_float = false;
    if (pos_ < text_.size() && text_[pos_] == '.') {
      is_float = true;
      ++pos_;
      if (pos_ >= text_.size() || !isDigit(text_[pos_])) {
        fail("missing digits after decimal point");
      }
      while (pos_ < text_.size() && isDigit(text_[pos_])) {
        ++pos_;
      }
    }
    if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
      is_float = true;
      ++pos_;
      if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) {
        ++pos_;
      }
      if (pos_ >= text_.size() || !isDigit(text_[pos_])) {
        fail("missing digits in exponent");
      }
      while (pos_ < text_.size() && isDigit(text_[pos_])) {
        ++pos_;
      }
    }
    const std::string_view token = text_.substr(start, pos_ - start);

    if (!is_float) {
      // 整数路径：按 uint64 累积，溢出则回退 double
      // Integer path: accumulate in uint64; fall back to double on overflow
      std::uint64_t magnitude = 0;
      bool overflow = false;
      for (const char ch : token) {
        if (ch == '-') {
          continue;
        }
        const auto digit = static_cast<std::uint64_t>(ch - '0');
        if (magnitude > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
          overflow = true;
          break;
        }
        magnitude = magnitude * 10 + digit;
      }
      if (!overflow) {
        const std::uint64_t int64_max =
          static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        if (token[0] == '-') {
          if (magnitude <= int64_max) {
            return Value(-static_cast<std::int64_t>(magnitude));
          }
          if (magnitude == int64_max + 1) {
            return Value(std::numeric_limits<std::int64_t>::min());
          }
        } else {
          if (magnitude <= int64_max) {
            return Value(static_cast<std::int64_t>(magnitude));
          }
          return Value(magnitude);
        }
      }
    }

    // double 路径
    // double path
    const std::string buffer(token);
    char * end = nullptr;
    const double value = std::strtod(buffer.c_str(), &end);
    if (end != buffer.c_str() + buffer.size()) {
      fail("malformed number");
    }
    if (!std::isfinite(value)) {
      fail("number out of representable range");
    }
    return Value(value);
  }

  void expectLiteral(std::string_view literal)
  {
    if (text_.substr(pos_, literal.size()) != literal) {
      fail("invalid literal");
    }
    pos_ += literal.size();
  }

  void skipWhitespace() noexcept
  {
    while (pos_ < text_.size()) {
      const char ch = text_[pos_];
      if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
        ++pos_;
      } else {
        break;
      }
    }
  }

  char peek() const noexcept
  {
    return pos_ < text_.size() ? text_[pos_] : '\0';
  }

  static bool isDigit(char ch) noexcept
  {
    return ch >= '0' && ch <= '9';
  }

  /// 抛出行列号与上下文指示的解析错误
  /// Throw a parse error carrying line/column and a context caret
  [[noreturn]] void fail(const std::string & what) const
  {
    std::size_t line = 1;
    std::size_t line_start = 0;
    for (std::size_t i = 0; i < pos_ && i < text_.size(); ++i) {
      if (text_[i] == '\n') {
        ++line;
        line_start = i + 1;
      }
    }
    const std::size_t column = pos_ - line_start + 1;

    std::size_t line_end = text_.size();
    for (std::size_t i = pos_; i < text_.size(); ++i) {
      if (text_[i] == '\n') {
        line_end = i;
        break;
      }
    }
    std::string context(text_.substr(line_start, line_end - line_start));
    if (!context.empty() && context.back() == '\r') {
      context.pop_back();
    }

    std::string message =
      "JSON parse error (line " + std::to_string(line) + ", column " +
      std::to_string(column) + "): " + what;
    if (!context.empty()) {
      message += "\n  " + context;
      message += "\n  " + std::string(pos_ - line_start, ' ') + '^';
    }
    throw JsonParseException(message, line, column);
  }

  std::string_view text_;
  std::size_t pos_ = 0;
};

void appendEscapedString(std::string & out, const std::string & value)
{
  out += '"';
  for (const char ch : value) {
    switch (ch) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(ch) < 0x20) {
          char escaped[8];
          std::snprintf(
            escaped, sizeof(escaped), "\\u%04x",
            static_cast<unsigned>(static_cast<unsigned char>(ch)));
          out += escaped;
        } else {
          out += ch;
        }
    }
  }
  out += '"';
}

void dumpInto(std::string & out, const Value & value, int indent)
{
  switch (value.type()) {
    case Type::Null:
      out += "null";
      return;
    case Type::Bool:
      out += value.as_bool() ? "true" : "false";
      return;
    case Type::Int:
      out += std::to_string(value.as_int64());
      return;
    case Type::UInt:
      out += std::to_string(value.as_uint64());
      return;
    case Type::Double: {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.17g", value.as_double());
        out += buffer;
        return;
      }
    case Type::String:
      appendEscapedString(out, value.as_string());
      return;
    case Type::Array: {
        const Value::Array & array = value.as_array();
        if (array.empty()) {
          out += "[]";
          return;
        }
        out += "[\n";
        for (std::size_t i = 0; i < array.size(); ++i) {
          out.append(static_cast<std::size_t>(indent + 2), ' ');
          dumpInto(out, array[i], indent + 2);
          if (i + 1 < array.size()) {
            out += ',';
          }
          out += '\n';
        }
        out.append(static_cast<std::size_t>(indent), ' ');
        out += ']';
        return;
      }
    case Type::Object: {
        const Value::Object & object = value.as_object();
        if (object.empty()) {
          out += "{}";
          return;
        }
        out += "{\n";
        std::size_t index = 0;
        for (const auto & [key, member] : object) {
          out.append(static_cast<std::size_t>(indent + 2), ' ');
          appendEscapedString(out, key);
          out += ": ";
          dumpInto(out, member, indent + 2);
          if (++index < object.size()) {
            out += ',';
          }
          out += '\n';
        }
        out.append(static_cast<std::size_t>(indent), ' ');
        out += '}';
        return;
      }
  }
}

}  // namespace

const char * typeName(Type type) noexcept
{
  switch (type) {
    case Type::Null:
      return "null";
    case Type::Bool:
      return "bool";
    case Type::Int:
      return "int64";
    case Type::UInt:
      return "uint64";
    case Type::Double:
      return "double";
    case Type::String:
      return "string";
    case Type::Array:
      return "array";
    case Type::Object:
      return "object";
  }
  return "unknown";
}

Type Value::type() const noexcept
{
  switch (storage_.index()) {
    case 0:
      return Type::Null;
    case 1:
      return Type::Bool;
    case 2:
      return Type::Int;
    case 3:
      return Type::UInt;
    case 4:
      return Type::Double;
    case 5:
      return Type::String;
    case 6:
      return Type::Array;
    default:
      return Type::Object;
  }
}

bool Value::as_bool() const
{
  if (const auto * value = std::get_if<bool>(&storage_)) {
    return *value;
  }
  throw JsonTypeException(
    std::string("value is not a boolean (actual type: ") + typeName(type()) + ")");
}

std::int64_t Value::as_int64() const
{
  if (const auto * value = std::get_if<std::int64_t>(&storage_)) {
    return *value;
  }
  if (const auto * value = std::get_if<std::uint64_t>(&storage_)) {
    if (*value <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
      return static_cast<std::int64_t>(*value);
    }
    throw JsonTypeException("integer value out of int64 range");
  }
  throw JsonTypeException(
    std::string("value is not an integer (actual type: ") + typeName(type()) + ")");
}

std::uint64_t Value::as_uint64() const
{
  if (const auto * value = std::get_if<std::uint64_t>(&storage_)) {
    return *value;
  }
  if (const auto * value = std::get_if<std::int64_t>(&storage_)) {
    if (*value >= 0) {
      return static_cast<std::uint64_t>(*value);
    }
    throw JsonTypeException("negative integer cannot be converted to uint64");
  }
  throw JsonTypeException(
    std::string("value is not an integer (actual type: ") + typeName(type()) + ")");
}

double Value::as_double() const
{
  if (const auto * value = std::get_if<double>(&storage_)) {
    return *value;
  }
  if (const auto * value = std::get_if<std::int64_t>(&storage_)) {
    return static_cast<double>(*value);
  }
  if (const auto * value = std::get_if<std::uint64_t>(&storage_)) {
    return static_cast<double>(*value);
  }
  throw JsonTypeException(
    std::string("value is not a number (actual type: ") + typeName(type()) + ")");
}

const std::string & Value::as_string() const
{
  if (const auto * value = std::get_if<std::string>(&storage_)) {
    return *value;
  }
  throw JsonTypeException(
    std::string("value is not a string (actual type: ") + typeName(type()) + ")");
}

const Value::Array & Value::as_array() const
{
  if (const auto * value = std::get_if<std::shared_ptr<const Array>>(&storage_)) {
    return **value;
  }
  throw JsonTypeException(
    std::string("value is not an array (actual type: ") + typeName(type()) + ")");
}

const Value::Object & Value::as_object() const
{
  if (const auto * value = std::get_if<std::shared_ptr<const Object>>(&storage_)) {
    return **value;
  }
  throw JsonTypeException(
    std::string("value is not an object (actual type: ") + typeName(type()) + ")");
}

const Value & Value::at(std::string_view key) const
{
  const Object * object = objectPtr();
  if (object == nullptr) {
    throw JsonTypeException(
      std::string("value is not an object (actual type: ") + typeName(type()) + ")");
  }
  const auto it = object->find(key);
  if (it == object->end()) {
    throw JsonTypeException("missing key: \"" + std::string(key) + "\"");
  }
  return it->second;
}

const Value & Value::at(std::size_t index) const
{
  const Array * array = arrayPtr();
  if (array == nullptr) {
    throw JsonTypeException(
      std::string("value is not an array (actual type: ") + typeName(type()) + ")");
  }
  if (index >= array->size()) {
    throw JsonTypeException(
      "array index out of range: " + std::to_string(index) + " >= " +
      std::to_string(array->size()));
  }
  return (*array)[index];
}

const Value & Value::operator[](std::string_view key) const noexcept
{
  if (const Object * object = objectPtr()) {
    const auto it = object->find(key);
    if (it != object->end()) {
      return it->second;
    }
  }
  return nullValue();
}

const Value & Value::operator[](std::size_t index) const noexcept
{
  if (const Array * array = arrayPtr()) {
    if (index < array->size()) {
      return (*array)[index];
    }
  }
  return nullValue();
}

bool Value::contains(std::string_view key) const noexcept
{
  const Object * object = objectPtr();
  return object != nullptr && object->find(key) != object->end();
}

std::size_t Value::size() const noexcept
{
  if (const Array * array = arrayPtr()) {
    return array->size();
  }
  if (const Object * object = objectPtr()) {
    return object->size();
  }
  return 0;
}

std::string Value::dump() const
{
  std::string out;
  dumpInto(out, *this, 0);
  return out;
}

const Value & Value::nullValue() noexcept
{
  static const Value kNull;
  return kNull;
}

const Value::Array * Value::arrayPtr() const noexcept
{
  const auto * holder = std::get_if<std::shared_ptr<const Array>>(&storage_);
  return holder != nullptr ? holder->get() : nullptr;
}

const Value::Object * Value::objectPtr() const noexcept
{
  const auto * holder = std::get_if<std::shared_ptr<const Object>>(&storage_);
  return holder != nullptr ? holder->get() : nullptr;
}

Value parse(std::string_view text)
{
  Parser parser(text);
  return parser.parseDocument();
}

}  // namespace json
}  // namespace pluginkit
