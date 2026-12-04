#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

#include "pluginkit/json.hpp"

namespace
{

using pluginkit::JsonParseException;
using pluginkit::JsonTypeException;
using pluginkit::json::parse;
using pluginkit::json::Type;
using pluginkit::json::Value;

TEST(JsonParse, NullBool)
{
  EXPECT_TRUE(parse("null").is_null());
  EXPECT_EQ(Type::Null, parse("null").type());
  EXPECT_TRUE(parse("true").as_bool());
  EXPECT_FALSE(parse("false").as_bool());
  EXPECT_EQ(Type::Bool, parse("false").type());
}

TEST(JsonParse, Integers)
{
  const Value value = parse("42");
  EXPECT_EQ(Type::Int, value.type());
  EXPECT_EQ(42, value.as_int64());
  EXPECT_EQ(42u, value.as_uint64());
  EXPECT_DOUBLE_EQ(42.0, value.as_double());

  EXPECT_EQ(-7, parse("-7").as_int64());
  EXPECT_EQ(0, parse("0").as_int64());

  // int64 极值
  // int64 extremes
  EXPECT_EQ(
    std::numeric_limits<std::int64_t>::max(),
    parse("9223372036854775807").as_int64());
  EXPECT_EQ(
    std::numeric_limits<std::int64_t>::min(),
    parse("-9223372036854775808").as_int64());

  // 超出 int64 的非负整数装入 uint64
  // Non-negative integers beyond int64 are stored as uint64
  const Value big = parse("18446744073709551615");
  EXPECT_EQ(Type::UInt, big.type());
  EXPECT_EQ(std::numeric_limits<std::uint64_t>::max(), big.as_uint64());
  EXPECT_EQ(Type::UInt, parse("9223372036854775808").type());
}

TEST(JsonParse, Doubles)
{
  EXPECT_EQ(Type::Double, parse("0.1").type());
  EXPECT_DOUBLE_EQ(0.1, parse("0.1").as_double());
  EXPECT_DOUBLE_EQ(2e3, parse("2e3").as_double());
  EXPECT_DOUBLE_EQ(2e3, parse("2E+3").as_double());
  EXPECT_DOUBLE_EQ(-2.5e-3, parse("-2.5E-3").as_double());
  EXPECT_DOUBLE_EQ(1e308, parse("1e308").as_double());
  // 整数部分超出 uint64 时回退 double
  // Falls back to double when the integer part exceeds uint64
  EXPECT_TRUE(parse("123456789012345678901234567890").is_double());
}

TEST(JsonParse, Strings)
{
  EXPECT_EQ("hello", parse("\"hello\"").as_string());
  EXPECT_EQ("", parse("\"\"").as_string());

  // 全部转义序列
  // All escape sequences
  EXPECT_EQ(
    std::string("a\"b\\c/d\be\ff\ng\rh\ti"),
    parse(R"("a\"b\\c\/d\be\ff\ng\rh\ti")").as_string());

  // \uXXXX（BMP）：中文
  // \uXXXX (BMP): Chinese text
  EXPECT_EQ("中文", parse(R"("\u4e2d\u6587")").as_string());

  // UTF-16 代理对：U+1F600 -> UTF-8 F0 9F 98 80
  // UTF-16 surrogate pair: U+1F600 -> UTF-8 F0 9F 98 80
  EXPECT_EQ("\xF0\x9F\x98\x80", parse(R"("\uD83D\uDE00")").as_string());
}

TEST(JsonParse, ObjectsAndArrays)
{
  const Value value = parse(R"({"a": 1, "b": [true, null, "x"], "c": {"d": 2.5}})");
  EXPECT_TRUE(value.is_object());
  EXPECT_EQ(3u, value.size());
  EXPECT_TRUE(value.contains("a"));
  EXPECT_FALSE(value.contains("z"));
  EXPECT_EQ(1, value.at("a").as_int64());
  ASSERT_EQ(3u, value.at("b").size());
  EXPECT_TRUE(value.at("b").at(0).as_bool());
  EXPECT_TRUE(value.at("b").at(1).is_null());
  EXPECT_EQ("x", value.at("b").at(2).as_string());
  EXPECT_DOUBLE_EQ(2.5, value.at("c").at("d").as_double());

  EXPECT_TRUE(parse("{}").is_object());
  EXPECT_EQ(0u, parse("{}").size());
  EXPECT_TRUE(parse("[]").is_array());
  EXPECT_EQ(0u, parse("[]").size());

  const Value nested = parse("[[1, [2, [3]]]]");
  EXPECT_EQ(3, nested.at(0).at(1).at(1).at(0).as_int64());
}

TEST(JsonParse, BomAndCrLf)
{
  const Value value = parse("\xEF\xBB\xBF{\r\n  \"a\": 1\r\n}\r\n");
  EXPECT_EQ(1, value.at("a").as_int64());
}

TEST(JsonValue, AccessorsAndDefaults)
{
  const Value value = parse(R"({"a": 1})");

  // operator[]：缺键返回静态 null 引用
  // operator[]: a missing key returns a reference to the static null value
  EXPECT_TRUE(value["missing"].is_null());
  EXPECT_EQ(&Value::nullValue(), &value["missing"]);
  // 非对象上按键访问同样返回 null
  // Keyed access on a non-object also returns null
  EXPECT_TRUE(parse("[1]")["x"].is_null());
  // 数组越界返回 null
  // Array out-of-bounds access returns null
  EXPECT_TRUE(parse("[1]")[5].is_null());
  EXPECT_EQ(1, parse("[1]")[0].as_int64());

  // at()：缺键/越界/类型不符抛 JsonTypeException
  // at(): missing key / out of bounds / type mismatch throw JsonTypeException
  EXPECT_THROW(value.at("missing"), JsonTypeException);
  EXPECT_THROW(parse("[1]").at(1), JsonTypeException);
  EXPECT_THROW(parse("\"s\"").as_int64(), JsonTypeException);
  EXPECT_THROW(parse("1").as_string(), JsonTypeException);
  EXPECT_THROW(parse("1").as_bool(), JsonTypeException);
  EXPECT_THROW(parse("1.5").as_int64(), JsonTypeException);
  // uint64 超出 int64 范围
  // uint64 value beyond the int64 range
  EXPECT_THROW(parse("18446744073709551615").as_int64(), JsonTypeException);
  // 负数无法转 uint64
  // Negative numbers cannot convert to uint64
  EXPECT_THROW(parse("-1").as_uint64(), JsonTypeException);

  // 非容器类型的 size() 为 0
  // size() of non-container types is 0
  EXPECT_EQ(0u, parse("\"abc\"").size());
}

TEST(JsonValue, Construction)
{
  Value object{Value::Object{{"k", Value(1)}, {"s", Value("v")}}};
  EXPECT_TRUE(object.is_object());
  EXPECT_EQ(1, object.at("k").as_int64());
  EXPECT_EQ("v", object.at("s").as_string());

  Value array{Value::Array{Value(true), Value(nullptr), Value(2.5)}};
  EXPECT_TRUE(array.is_array());
  ASSERT_EQ(3u, array.size());
  EXPECT_TRUE(array[0].as_bool());
  EXPECT_TRUE(array[1].is_null());
  EXPECT_DOUBLE_EQ(2.5, array[2].as_double());

  // 复制/移动保持内容一致（只读共享语义）
  // Copy/move preserve the content (read-only shared semantics)
  Value copy = object;
  EXPECT_EQ(copy.dump(), object.dump());
  Value moved = std::move(copy);
  EXPECT_EQ(moved.dump(), object.dump());
}

TEST(JsonValue, Dump)
{
  EXPECT_EQ("null", Value().dump());
  EXPECT_EQ("true", Value(true).dump());
  EXPECT_EQ("42", Value(42).dump());
  EXPECT_EQ("-7", Value(-7).dump());
  EXPECT_EQ("\"a\\\"b\"", Value("a\"b").dump());
  EXPECT_EQ("[]", Value(Value::Array{}).dump());
  EXPECT_EQ("{}", Value(Value::Object{}).dump());

  const Value value = parse(R"({"a": [1, 2], "b": {"c": true}})");
  const std::string dumped = value.dump();
  // dump 结果可被再次解析且输出稳定
  // The dump output can be parsed again and is stable
  EXPECT_EQ(parse(dumped).dump(), dumped);
  EXPECT_NE(std::string::npos, dumped.find("\"a\": ["));
}

TEST(JsonParse, ErrorsWithPosition)
{
  // 未闭合对象：EOF 定位到第 1 行第 2 列
  // Unclosed object: EOF located at line 1, column 2
  try {
    parse("{");
    FAIL() << "应当抛出 JsonParseException";
  } catch (const JsonParseException & e) {
    EXPECT_EQ(1u, e.line());
    EXPECT_EQ(2u, e.column());
  }

  // 数组多写一个逗号：第 2 行第 11 列
  // Extra comma in an array: line 2, column 11
  try {
    parse("{\n  \"a\": [1,,]\n}");
    FAIL() << "应当抛出 JsonParseException";
  } catch (const JsonParseException & e) {
    EXPECT_EQ(2u, e.line());
    EXPECT_EQ(11u, e.column());
  }
}

TEST(JsonParse, InvalidInputs)
{
  EXPECT_THROW(parse(""), JsonParseException);            // 空文本 / empty text
  EXPECT_THROW(parse("   "), JsonParseException);         // 仅空白 / whitespace only
  EXPECT_THROW(parse("\"abc"), JsonParseException);       // 字符串未闭合 / unterminated string
  EXPECT_THROW(parse(R"("a\q")"), JsonParseException);    // 非法转义 / invalid escape
  EXPECT_THROW(parse("\"a\nb\""), JsonParseException);    // 未转义控制字符 / unescaped control character
  EXPECT_THROW(parse("01"), JsonParseException);          // 前导零 / leading zero
  EXPECT_THROW(parse(".5"), JsonParseException);          // 非法数值起始 / invalid number start
  EXPECT_THROW(parse("1."), JsonParseException);          // 小数点后缺数字 / missing digits after the decimal point
  EXPECT_THROW(parse("1e"), JsonParseException);          // 指数缺数字 / missing exponent digits
  EXPECT_THROW(parse("tru"), JsonParseException);         // 非法字面量 / invalid literal
  EXPECT_THROW(parse("{} {}"), JsonParseException);       // 顶层多余内容 / trailing content at top level
  EXPECT_THROW(parse(R"({"a":1,"a":2})"), JsonParseException);  // 重复键 / duplicate key
  EXPECT_THROW(parse(R"("\uD800")"), JsonParseException);       // 孤立高位代理 / lone high surrogate
  EXPECT_THROW(parse(R"("\uDC00")"), JsonParseException);       // 孤立低位代理 / lone low surrogate
  EXPECT_THROW(parse("1e400"), JsonParseException);             // 数值溢出 / numeric overflow
  EXPECT_THROW(parse("[1,]"), JsonParseException);              // 数组多余逗号 / extra comma in array
  EXPECT_THROW(parse(R"({"a":1,})"), JsonParseException);       // 对象多余逗号 / extra comma in object
}

TEST(JsonParse, DepthLimit)
{
  // 256 层合法
  // 256 levels are legal
  const std::string ok = std::string(256, '[') + std::string(256, ']');
  EXPECT_NO_THROW(parse(ok));
  // 257 层超过上限
  // 257 levels exceed the limit
  const std::string deep = std::string(257, '[') + std::string(257, ']');
  EXPECT_THROW(parse(deep), JsonParseException);
}

TEST(JsonValue, TypeName)
{
  EXPECT_STREQ("null", pluginkit::json::typeName(Type::Null));
  EXPECT_STREQ("string", pluginkit::json::typeName(Type::String));
  EXPECT_STREQ("object", pluginkit::json::typeName(Type::Object));
}

}  // namespace
