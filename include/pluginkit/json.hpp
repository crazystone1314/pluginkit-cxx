#ifndef PLUGINKIT__JSON_HPP_
#define PLUGINKIT__JSON_HPP_

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{
namespace json
{

/// JSON 值类型
/// JSON value type
enum class Type
{
  Null,
  Bool,
  Int,
  UInt,
  Double,
  String,
  Array,
  Object,
};

/// 类型名（英文，供错误消息与调试）
/// Type name (English, used in error messages and debugging)
PLUGINKIT_PUBLIC const char * typeName(Type type) noexcept;

/// JSON 值（DOM 节点）
///
/// 不可变语义：解析完成后仅支持读取；容器成员通过 shared_ptr 共享，
/// 复制 Value 为浅复制（廉价且对只读访问语义透明）。
/// JSON value (DOM node)
///
/// Immutable semantics: after parsing only read access is supported; container members
/// are shared through shared_ptr, so copying a Value is a shallow copy
/// (cheap and semantically transparent for read-only access).
class PLUGINKIT_PUBLIC Value
{
public:
  using Array = std::vector<Value>;
  /// 透明比较器，支持用 std::string_view 查找而不分配内存
  /// Transparent comparator: allows lookup with std::string_view without allocating memory
  using Object = std::map<std::string, Value, std::less<>>;

  Value() noexcept = default;
  Value(std::nullptr_t) noexcept {}
  Value(bool value) noexcept
  : storage_(value) {}

  /// 整数构造：装入 int64；超出 int64 范围的非负值装入 uint64
  /// Integer constructor: stores into int64; non-negative values beyond the int64 range are stored as uint64
  template<class T>
    requires std::integral<T> && (!std::same_as<std::remove_cv_t<T>, bool>)
  Value(T value) noexcept
  {
    if constexpr (std::is_signed_v<T>) {
      storage_ = static_cast<std::int64_t>(value);
    } else if (value <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
      storage_ = static_cast<std::int64_t>(value);
    } else {
      storage_ = static_cast<std::uint64_t>(value);
    }
  }

  template<std::floating_point T>
  Value(T value) noexcept
  : storage_(static_cast<double>(value)) {}

  Value(std::string value)
  : storage_(std::move(value)) {}
  Value(const char * value)
  : storage_(std::string(value)) {}
  Value(Array value)
  : storage_(std::make_shared<const Array>(std::move(value))) {}
  Value(Object value)
  : storage_(std::make_shared<const Object>(std::move(value))) {}

  Value(const Value &) = default;
  Value(Value &&) noexcept = default;
  Value & operator=(const Value &) = default;
  Value & operator=(Value &&) noexcept = default;
  ~Value() = default;

  Type type() const noexcept;

  bool is_null() const noexcept {return std::holds_alternative<std::nullptr_t>(storage_);}
  bool is_bool() const noexcept {return std::holds_alternative<bool>(storage_);}
  bool is_int() const noexcept
  {
    return std::holds_alternative<std::int64_t>(storage_) ||
           std::holds_alternative<std::uint64_t>(storage_);
  }
  bool is_uint() const noexcept {return std::holds_alternative<std::uint64_t>(storage_);}
  bool is_double() const noexcept {return std::holds_alternative<double>(storage_);}
  bool is_number() const noexcept {return is_int() || is_double();}
  bool is_string() const noexcept {return std::holds_alternative<std::string>(storage_);}
  bool is_array() const noexcept
  {
    return std::holds_alternative<std::shared_ptr<const Array>>(storage_);
  }
  bool is_object() const noexcept
  {
    return std::holds_alternative<std::shared_ptr<const Object>>(storage_);
  }

  /// 以下访问器类型不符时抛 JsonTypeException
  /// The accessors below throw JsonTypeException on type mismatch
  bool as_bool() const;
  /// 仅接受 Int 或范围内的 UInt
  /// Accepts only Int, or UInt within the int64 range
  std::int64_t as_int64() const;
  /// 仅接受 UInt 或非负 Int
  /// Accepts only UInt, or non-negative Int
  std::uint64_t as_uint64() const;
  /// 接受 Int/UInt/Double
  /// Accepts Int/UInt/Double
  double as_double() const;
  const std::string & as_string() const;
  const Array & as_array() const;
  const Object & as_object() const;

  /// 按键访问对象成员；非对象或缺失抛 JsonTypeException
  /// Access an object member by key; throws JsonTypeException if not an object or the key is missing
  const Value & at(std::string_view key) const;
  /// 按索引访问数组元素；非数组或越界抛 JsonTypeException
  /// Access an array element by index; throws JsonTypeException if not an array or out of bounds
  const Value & at(std::size_t index) const;

  /// 同 at()，但缺失/类型不符时返回静态 null 值引用（不抛异常）
  /// Same as at(), but returns a reference to a static null value on missing key/type mismatch (never throws)
  const Value & operator[](std::string_view key) const noexcept;
  const Value & operator[](std::size_t index) const noexcept;

  bool contains(std::string_view key) const noexcept;
  /// 数组元素数 / 对象键数，其余类型返回 0
  /// Number of array elements / object keys; other types return 0
  std::size_t size() const noexcept;

  /// 调试用序列化（2 空格缩进）
  /// Serialization for debugging (2-space indentation)
  std::string dump() const;

  /// 全局静态 null 值，供缺键/越界返回
  /// Global static null value, returned for missing keys / out-of-range access
  static const Value & nullValue() noexcept;

private:
  const Array * arrayPtr() const noexcept;
  const Object * objectPtr() const noexcept;

  using Storage = std::variant<
    std::nullptr_t, bool, std::int64_t, std::uint64_t, double, std::string,
    std::shared_ptr<const Array>, std::shared_ptr<const Object>>;
  Storage storage_{};
};

/// 解析 JSON 文本；语法错误抛 JsonParseException（含行列号与上下文）
///
/// 支持 RFC 8259 严格语法；容忍 UTF-8 BOM 与 CRLF；嵌套深度上限 256；
/// 对象重复键与孤立 UTF-16 代理视为错误。
/// Parse JSON text; throws JsonParseException on syntax errors (line/column and context included)
///
/// Supports strict RFC 8259 syntax; tolerates UTF-8 BOM and CRLF; nesting depth limit is 256;
/// duplicate object keys and lone UTF-16 surrogates are treated as errors.
PLUGINKIT_PUBLIC Value parse(std::string_view text);

}  // namespace json
}  // namespace pluginkit

#endif  // PLUGINKIT__JSON_HPP_
