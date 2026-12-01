#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "pluginkit/manifest_locator.hpp"

namespace
{

namespace fs = std::filesystem;

using pluginkit::ManifestLocator;

class ManifestLocatorTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    root_ = fs::temp_directory_path() / "pluginkit_locator_test";
    fs::remove_all(root_);
    fs::create_directories(root_ / "sub");
    fs::create_directories(root_ / "dir2");
    writeFile(root_ / "a.plugin.json");
    writeFile(root_ / "b.txt");
    writeFile(root_ / "sub" / "c.plugin.json");   // 子目录：非递归扫描不应发现 / subdirectory: non-recursive scan must not find it
    writeFile(root_ / "dir2" / "d.plugin.json");
    writeFile(root_ / "dir2" / "e.plugin.json");
  }

  void TearDown() override
  {
    fs::remove_all(root_);
  }

  static void writeFile(const fs::path & path)
  {
    std::ofstream stream(path, std::ios::binary);
    ASSERT_TRUE(stream.good());
    stream << R"({"schema_version": 1, "library": {"path": "x"}, "plugins": []})";
  }

  static bool containsFile(const std::vector<fs::path> & manifests, const std::string & name)
  {
    return std::any_of(
      manifests.begin(), manifests.end(),
      [&name](const fs::path & path) {return path.filename().string() == name;});
  }

  fs::path root_;
};

TEST_F(ManifestLocatorTest, ExplicitFile)
{
  const auto manifests = ManifestLocator::findManifests({root_ / "a.plugin.json"});
  EXPECT_TRUE(containsFile(manifests, "a.plugin.json"));
  EXPECT_FALSE(containsFile(manifests, "c.plugin.json"));
}

TEST_F(ManifestLocatorTest, ExplicitDirectoryNonRecursive)
{
  const auto manifests = ManifestLocator::findManifests({root_});
  EXPECT_TRUE(containsFile(manifests, "a.plugin.json"));   // 顶层清单 / top-level manifest
  EXPECT_FALSE(containsFile(manifests, "b.txt"));          // 非清单文件 / not a manifest
  EXPECT_FALSE(containsFile(manifests, "c.plugin.json"));  // 子目录不递归 / subdirectories are not scanned
}

TEST_F(ManifestLocatorTest, DeduplicatesFileAndDirectory)
{
  const auto manifests =
    ManifestLocator::findManifests({root_ / "a.plugin.json", root_});
  const auto count = std::count_if(
    manifests.begin(), manifests.end(),
    [](const fs::path & path) {return path.filename().string() == "a.plugin.json";});
  EXPECT_EQ(1, count);
}

TEST_F(ManifestLocatorTest, ExtraSearchDirs)
{
  const auto manifests = ManifestLocator::findManifests({}, {root_ / "dir2"});
  EXPECT_TRUE(containsFile(manifests, "d.plugin.json"));
  EXPECT_TRUE(containsFile(manifests, "e.plugin.json"));
  EXPECT_FALSE(containsFile(manifests, "a.plugin.json"));
}

TEST_F(ManifestLocatorTest, EnvironmentVariable)
{
  const std::string value = (root_ / "dir2").string();
#if defined(_WIN32)
  ASSERT_EQ(0, _putenv_s("PLUGINKIT_PLUGIN_PATH", value.c_str()));
#else
  ASSERT_EQ(0, setenv("PLUGINKIT_PLUGIN_PATH", value.c_str(), 1));
#endif
  const auto manifests = ManifestLocator::findManifests({});
#if defined(_WIN32)
  _putenv_s("PLUGINKIT_PLUGIN_PATH", "");
#else
  unsetenv("PLUGINKIT_PLUGIN_PATH");
#endif
  EXPECT_TRUE(containsFile(manifests, "d.plugin.json"));
}

TEST_F(ManifestLocatorTest, MissingExplicitPathIgnored)
{
  const auto manifests =
    ManifestLocator::findManifests({root_ / "no_such_dir", root_ / "no_such.plugin.json"});
  EXPECT_TRUE(manifests.empty() || !containsFile(manifests, "no_such.plugin.json"));
}

TEST(ManifestLocatorExecutable, ExecutablePathAvailable)
{
  // Linux 读 /proc/self/exe、Windows GetModuleFileNameW：测试进程均应可解析
  // Linux reads /proc/self/exe, Windows uses GetModuleFileNameW: the test process must resolve on both
  const fs::path executable = ManifestLocator::executablePath();
#if defined(__linux__) || defined(_WIN32)
  EXPECT_FALSE(executable.empty());
  EXPECT_TRUE(fs::exists(executable));
#else
  (void)executable;
#endif
}

}  // namespace
