#include "pluginkit/logger.hpp"

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <utility>

namespace pluginkit
{

namespace
{

/// 默认实现：写 stderr
/// Default implementation: writes to stderr
class StderrLogger final : public Logger
{
public:
  void log(LogLevel level, std::string_view message) override
  {
    std::fprintf(
      stderr, "[pluginkit][%s] %.*s\n", logLevelName(level),
      static_cast<int>(message.size()), message.data());
    std::fflush(stderr);
  }
};

/// PLUGINKIT_DEBUG=1 开启 Debug 级日志
/// PLUGINKIT_DEBUG=1 enables Debug-level logging
bool debugEnabled()
{
  const char * value = std::getenv("PLUGINKIT_DEBUG");
  return value != nullptr && std::string_view(value) == "1";
}

/// 全局 logger 槽位（由 g_logger_mutex 保护）
/// Global logger slot (guarded by g_logger_mutex)
std::mutex g_logger_mutex;
std::shared_ptr<Logger> g_logger;

}  // namespace

const char * logLevelName(LogLevel level) noexcept
{
  switch (level) {
    case LogLevel::Debug:
      return "DEBUG";
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Warn:
      return "WARN";
    case LogLevel::Error:
      return "ERROR";
  }
  return "UNKNOWN";
}

void setLogger(std::shared_ptr<Logger> logger)
{
  std::lock_guard<std::mutex> lock(g_logger_mutex);
  g_logger = std::move(logger);
}

void detail::log(LogLevel level, std::string_view message) noexcept
{
  if (level == LogLevel::Debug && !debugEnabled()) {
    return;
  }
  // 日志不得抛出：串行化调用并对所有异常默认吞掉
  // Logging must not throw: calls are serialized and all exceptions are swallowed
  std::lock_guard<std::mutex> lock(g_logger_mutex);
  try {
    if (g_logger) {
      g_logger->log(level, message);
    } else {
      StderrLogger{}.log(level, message);
    }
  } catch (...) {
  }
}

}  // namespace pluginkit
