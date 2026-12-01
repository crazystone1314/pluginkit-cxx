#ifndef PLUGINKIT__LOGGER_HPP_
#define PLUGINKIT__LOGGER_HPP_

#include <memory>
#include <string_view>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 日志级别
/// Log level
enum class LogLevel
{
  Debug,
  Info,
  Warn,
  Error,
};

/// 级别名（英文，用于日志输出）
/// Level name (English, used in log output)
PLUGINKIT_PUBLIC const char * logLevelName(LogLevel level) noexcept;

/// 可注入的日志接口
///
/// 默认实现输出到 stderr，格式：[pluginkit][WARN] message。
/// 宿主可继承并调用 setLogger() 接入自有日志系统。
/// Injectable logging interface
///
/// The default implementation writes to stderr as: [pluginkit][WARN] message.
/// The host can subclass it and call setLogger() to integrate its own logging system.
class PLUGINKIT_PUBLIC Logger
{
public:
  virtual ~Logger() = default;
  virtual void log(LogLevel level, std::string_view message) = 0;
};

/// 全局注入 logger；传入 nullptr 恢复默认（stderr）实现
/// Globally inject a logger; pass nullptr to restore the default (stderr) implementation
PLUGINKIT_PUBLIC void setLogger(std::shared_ptr<Logger> logger);

namespace detail
{

/// 库内日志入口：统一加锁转发；Debug 级别受环境变量 PLUGINKIT_DEBUG=1 控制
/// In-library log entry: forwards under a single lock; Debug level is gated by the PLUGINKIT_DEBUG=1 environment variable
PLUGINKIT_PUBLIC void log(LogLevel level, std::string_view message) noexcept;

}  // namespace detail

}  // namespace pluginkit

#endif  // PLUGINKIT__LOGGER_HPP_
