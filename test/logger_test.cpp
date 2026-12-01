#include <gtest/gtest.h>

#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "pluginkit/logger.hpp"

namespace
{

using pluginkit::LogLevel;

class CapturingLogger final : public pluginkit::Logger
{
public:
  void log(LogLevel level, std::string_view message) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.emplace_back(level, std::string(message));
  }

  std::vector<std::pair<LogLevel, std::string>> entries() const
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
  }

private:
  mutable std::mutex mutex_;
  std::vector<std::pair<LogLevel, std::string>> entries_;
};

TEST(Logger, CustomLoggerReceivesMessages)
{
  auto logger = std::make_shared<CapturingLogger>();
  pluginkit::setLogger(logger);

  pluginkit::detail::log(LogLevel::Info, "hello logger");
  pluginkit::detail::log(LogLevel::Warn, "warn message");
  pluginkit::detail::log(LogLevel::Error, "boom");

  // 恢复默认实现
  // Restore the default implementation
  pluginkit::setLogger(nullptr);

  const auto entries = logger->entries();
  ASSERT_EQ(3u, entries.size());
  EXPECT_EQ(LogLevel::Info, entries[0].first);
  EXPECT_EQ("hello logger", entries[0].second);
  EXPECT_EQ(LogLevel::Warn, entries[1].first);
  EXPECT_EQ(LogLevel::Error, entries[2].first);
  EXPECT_EQ("boom", entries[2].second);
}

TEST(Logger, DebugGatedWithoutEnvironment)
{
  // 假定测试进程未设置 PLUGINKIT_DEBUG（常规测试环境）
  // Assume the test process has no PLUGINKIT_DEBUG set (normal test environment)
  auto logger = std::make_shared<CapturingLogger>();
  pluginkit::setLogger(logger);

  pluginkit::detail::log(LogLevel::Debug, "should be gated");
  pluginkit::detail::log(LogLevel::Info, "should pass");

  pluginkit::setLogger(nullptr);

  const auto entries = logger->entries();
  ASSERT_EQ(1u, entries.size());
  EXPECT_EQ(LogLevel::Info, entries[0].first);
}

TEST(Logger, LevelNames)
{
  EXPECT_STREQ("DEBUG", pluginkit::logLevelName(LogLevel::Debug));
  EXPECT_STREQ("INFO", pluginkit::logLevelName(LogLevel::Info));
  EXPECT_STREQ("WARN", pluginkit::logLevelName(LogLevel::Warn));
  EXPECT_STREQ("ERROR", pluginkit::logLevelName(LogLevel::Error));
}

}  // namespace
