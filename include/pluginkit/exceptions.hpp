#ifndef PLUGINKIT__EXCEPTIONS_HPP_
#define PLUGINKIT__EXCEPTIONS_HPP_

#include <cstddef>
#include <stdexcept>
#include <string>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 所有 pluginkit 异常的基类
class PLUGINKIT_PUBLIC PluginkitException : public std::runtime_error
{
public:
  explicit PluginkitException(const std::string & message)
  : std::runtime_error(message) {}
};

/// JSON 语法错误，携带出错位置（行号/列号均为 1 基）
class PLUGINKIT_PUBLIC JsonParseException : public PluginkitException
{
public:
  JsonParseException(const std::string & message, std::size_t line, std::size_t column)
  : PluginkitException(message), line_(line), column_(column) {}

  /// 出错行号（1 基）
  std::size_t line() const noexcept {return line_;}
  /// 出错列号（1 基，按字节计）
  std::size_t column() const noexcept {return column_;}

private:
  std::size_t line_;
  std::size_t column_;
};

/// JSON 访问错误：类型不符、缺少键、数组越界
class PLUGINKIT_PUBLIC JsonTypeException : public PluginkitException
{
public:
  explicit JsonTypeException(const std::string & message)
  : PluginkitException(message) {}
};

/// 清单格式错误：schema_version 不符、缺字段、类型不符、标识符非法、重名等
class PLUGINKIT_PUBLIC ManifestFormatException : public PluginkitException
{
public:
  explicit ManifestFormatException(const std::string & message)
  : PluginkitException(message) {}
};

/// 插件查找名未在清单中声明（异常消息中携带查找名）
class PLUGINKIT_PUBLIC PluginNotFoundException : public PluginkitException
{
public:
  explicit PluginNotFoundException(const std::string & message)
  : PluginkitException(message) {}
};

/// 动态库加载失败（异常消息中携带 OS 错误原文与已尝试路径）
class PLUGINKIT_PUBLIC LibraryLoadException : public PluginkitException
{
public:
  explicit LibraryLoadException(const std::string & message)
  : PluginkitException(message) {}
};

/// 动态库卸载失败或库未加载时要求卸载
class PLUGINKIT_PUBLIC LibraryUnloadException : public PluginkitException
{
public:
  explicit LibraryUnloadException(const std::string & message)
  : PluginkitException(message) {}
};

/// 插件实例创建失败：基类不匹配、构造参数签名不匹配、插件构造函数抛出异常
class PLUGINKIT_PUBLIC CreateClassException : public PluginkitException
{
public:
  explicit CreateClassException(const std::string & message)
  : PluginkitException(message) {}
};

}  // namespace pluginkit

#endif  // PLUGINKIT__EXCEPTIONS_HPP_
