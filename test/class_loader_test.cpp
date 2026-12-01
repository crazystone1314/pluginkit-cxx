#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "pluginkit/class_loader.hpp"
#include "pluginkit/exceptions.hpp"
#include "base.hpp"

namespace
{

namespace fs = std::filesystem;

using pluginkit::ClassLoader;
using pluginkit::CreateClassException;
using pluginkit::LibraryLoadException;
using pluginkit::ManifestFormatException;
using pluginkit::PluginNotFoundException;
using TestLoader = ClassLoader<test_base::Fubar>;

/// JSON 字符串中的路径统一用正斜杠（Windows 反斜杠会产生非法转义）
/// Paths inside JSON strings use forward slashes (Windows backslashes would form illegal escapes)
std::string jsonPath(const fs::path & path)
{
  std::string text = path.string();
  std::replace(text.begin(), text.end(), '\\', '/');
  return text;
}

class ClassLoaderTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    root_ = fs::temp_directory_path() / "pluginkit_class_loader_test";
    fs::remove_all(root_);
    fs::create_directories(root_);

    // 绝对路径清单（插件库位于构建目录）
    // Manifest with an absolute path (the plugin library lives in the build directory)
    manifest_abs_ = root_ / "abs.plugin.json";
    writeText(
      manifest_abs_,
      manifestJson(jsonPath(PLUGINKIT_TEST_PLUGINS1_PATH), R"(
        { "name": "en", "type": "test_plugins1::Foo",
          "base_class_type": "test_base::Fubar",
          "description": "english", "dependencies": ["loud"] },
        { "name": "loud", "type": "test_plugins1::Bar",
          "base_class_type": "test_base::Fubar" },
        { "name": "widget", "type": "test_plugins1::Widget",
          "base_class_type": "test_base::Fubar" }
      )"));

    // 相对路径清单：插件库拷贝到清单同目录，声明裸名（测试 lib 前缀/suffix 解析）
    // Manifest with a relative path: the plugin library is copied next to the manifest and declared
    // by its bare name (exercises the lib prefix/suffix resolution)
    const fs::path plugin_source(PLUGINKIT_TEST_PLUGINS1_PATH);
    plugin_copy_ = root_ / plugin_source.filename();
    fs::copy_file(plugin_source, plugin_copy_);
    manifest_rel_ = root_ / "rel.plugin.json";
    writeText(
      manifest_rel_,
      manifestJson("pluginkit_test_plugins1", R"(
        { "name": "rel/en", "type": "test_plugins1::Foo",
          "base_class_type": "test_base::Fubar" }
      )"));
  }

  void TearDown() override
  {
    fs::remove_all(root_);
  }

  static void writeText(const fs::path & path, const std::string & text)
  {
    std::ofstream stream(path, std::ios::binary);
    ASSERT_TRUE(stream.good());
    stream << text;
  }

  /// 构造单清单 JSON 文本；entries 为 plugins 数组内容（逗号分隔的对象）
  /// Build the JSON of a single-manifest file; entries is the plugins array body (comma-separated objects)
  static std::string manifestJson(
    const std::string & library_path, const std::string & entries)
  {
    return "{\n\"schema_version\": 1,\n\"library\": { \"path\": \"" + library_path +
           "\" },\n\"plugins\": [" + entries + "]\n}";
  }

  fs::path root_;
  fs::path manifest_abs_;
  fs::path manifest_rel_;
  fs::path plugin_copy_;
};

TEST_F(ClassLoaderTest, ScansAndQueries)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  EXPECT_EQ("test_base::Fubar", loader.getBaseClassType());
  const std::vector<std::string> declared = loader.getDeclaredClasses();
  EXPECT_EQ((std::vector<std::string>{"en", "loud", "widget"}), declared);

  EXPECT_TRUE(loader.isClassAvailable("en"));
  EXPECT_FALSE(loader.isClassAvailable("nope"));
  EXPECT_FALSE(loader.isClassLoaded("en"));

  EXPECT_EQ("english", loader.getClassDescription("en"));
  EXPECT_EQ("test_plugins1::Foo", loader.getClassType("en"));
  EXPECT_EQ(fs::path(manifest_abs_).lexically_normal().string(), loader.getPluginManifestPath("en"));
  EXPECT_EQ((std::vector<std::string>{"loud"}), loader.getClassDependencies("en"));
  EXPECT_TRUE(loader.getClassDependencies("loud").empty());
  EXPECT_EQ(
    fs::path(PLUGINKIT_TEST_PLUGINS1_PATH).lexically_normal().string(),
    loader.getClassLibraryPath("en"));
}

TEST_F(ClassLoaderTest, CreateSharedDefaultCtor)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  auto instance = loader.createSharedInstance("en");
  ASSERT_NE(nullptr, instance);
  EXPECT_EQ("test_plugins1::Foo", instance->name());
  EXPECT_TRUE(loader.isClassLoaded("en"));
  EXPECT_EQ(1u, loader.getRegisteredLibraries().size());

  instance.reset();
  EXPECT_FALSE(loader.isClassLoaded("en"));
  EXPECT_TRUE(loader.getRegisteredLibraries().empty());
}

TEST_F(ClassLoaderTest, CreateSharedWithArgs)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  auto instance = loader.createSharedInstance("loud", std::string("!"));
  ASSERT_NE(nullptr, instance);
  EXPECT_EQ("test_plugins1::Bar!", instance->name());
}

TEST_F(ClassLoaderTest, CreateUnique)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  {
    TestLoader::UniquePtr instance = loader.createUniqueInstance("widget");
    ASSERT_NE(nullptr, instance);
    EXPECT_EQ("test_plugins1::Widget", instance->name());
    EXPECT_TRUE(loader.isClassLoaded("widget"));
  }
  EXPECT_FALSE(loader.isClassLoaded("widget"));
}

TEST_F(ClassLoaderTest, CreateUnmanaged)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  test_base::Fubar * raw = loader.createUnmanagedInstance("en");
  ASSERT_NE(nullptr, raw);
  EXPECT_EQ("test_plugins1::Foo", raw->name());
  EXPECT_TRUE(loader.isClassLoaded("en"));

  delete raw;
  // 裸指针契约：调用方负责卸载（此前库保持加载）
  // Raw-pointer contract: the caller performs the unload (the library stays loaded until then)
  EXPECT_TRUE(loader.isClassLoaded("en"));
  EXPECT_EQ(0, loader.unloadLibraryForClass("en"));
  EXPECT_FALSE(loader.isClassLoaded("en"));
}

TEST_F(ClassLoaderTest, ConstructorArgsMismatchThrows)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  // 缺参数
  // Missing arguments
  EXPECT_THROW(loader.createSharedInstance("loud"), CreateClassException);
  // 类型不符
  // Wrong argument type
  EXPECT_THROW(loader.createSharedInstance("loud", 42), CreateClassException);
  // 失败后库引用计数已回滚
  // The library reference count is rolled back after the failure
  EXPECT_FALSE(loader.isClassLoaded("loud"));
}

TEST_F(ClassLoaderTest, UnknownPluginThrows)
{
  TestLoader loader("test_base::Fubar", {manifest_abs_});

  EXPECT_THROW(loader.createSharedInstance("nope"), PluginNotFoundException);
  EXPECT_THROW(loader.getClassDescription("nope"), PluginNotFoundException);
  EXPECT_THROW(loader.isClassLoaded("nope"), PluginNotFoundException);
  EXPECT_THROW(loader.loadLibraryForClass("nope"), PluginNotFoundException);
}

TEST_F(ClassLoaderTest, RelativePathResolution)
{
  TestLoader loader("test_base::Fubar", {manifest_rel_});

  auto instance = loader.createSharedInstance("rel/en");
  ASSERT_NE(nullptr, instance);
  EXPECT_EQ("test_plugins1::Foo", instance->name());
  EXPECT_TRUE(fs::exists(loader.getClassLibraryPath("rel/en")));
}

TEST_F(ClassLoaderTest, MissingLibraryThrows)
{
  const fs::path manifest = root_ / "missing.plugin.json";
  writeText(
    manifest,
    manifestJson("no_such_library_xyz", R"(
      { "name": "broken", "type": "ns::Broken", "base_class_type": "test_base::Fubar" }
    )"));

  TestLoader loader("test_base::Fubar", {manifest});
  EXPECT_TRUE(loader.isClassAvailable("broken"));
  EXPECT_THROW(loader.createSharedInstance("broken"), LibraryLoadException);
  EXPECT_THROW(loader.loadLibraryForClass("broken"), LibraryLoadException);
}

TEST_F(ClassLoaderTest, BadSchemaThrowsAtConstruction)
{
  const fs::path manifest = root_ / "bad_schema.plugin.json";
  writeText(
    manifest,
    R"({"schema_version": 2, "library": {"path": ""}, "plugins": []})");
  EXPECT_THROW(TestLoader("test_base::Fubar", {manifest}), ManifestFormatException);
}

TEST_F(ClassLoaderTest, FiltersOtherBaseClasses)
{
  const fs::path manifest = root_ / "other_base.plugin.json";
  writeText(
    manifest,
    manifestJson(jsonPath(PLUGINKIT_TEST_PLUGINS1_PATH), R"(
      { "name": "other/x", "type": "test_plugins1::Foo", "base_class_type": "other::Base" }
    )"));
  TestLoader loader("test_base::Fubar", {manifest});
  EXPECT_FALSE(loader.isClassAvailable("other/x"));
  EXPECT_TRUE(loader.getDeclaredClasses().empty());
}

TEST_F(ClassLoaderTest, RefreshPicksUpNewManifest)
{
  // 以目录为清单输入：目录内新增清单后可被 refresh 发现
  // Use a directory as the manifest input: manifests added to it are discovered after refresh
  TestLoader loader("test_base::Fubar", {root_});
  EXPECT_TRUE(loader.isClassAvailable("en"));
  EXPECT_FALSE(loader.isClassAvailable("extra"));

  writeText(
    root_ / "more.plugin.json",
    manifestJson(jsonPath(PLUGINKIT_TEST_PLUGINS1_PATH), R"(
      { "name": "extra", "type": "test_plugins1::Foo", "base_class_type": "test_base::Fubar" }
    )"));

  loader.refreshDeclaredClasses();
  EXPECT_TRUE(loader.isClassAvailable("extra"));
  EXPECT_TRUE(loader.isClassAvailable("rel/en"));  // 原有清单仍在 / the original manifests are still present
}

}  // namespace
