#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/json.hpp"
#include "pluginkit/plugin_manifest.hpp"

namespace
{

using pluginkit::JsonParseException;
using pluginkit::ManifestFormatException;
using pluginkit::PluginManifest;

constexpr const char * kValidManifest = R"({
  "schema_version": 1,
  "library": { "path": "my_plugins", "name": "pkg", "version": "1.2.3" },
  "plugins": [
    {
      "name": "greeter/en",
      "type": "ns::En",
      "base_class_type": "ns::Base",
      "description": "英文问候",
      "dependencies": ["greeter/base"]
    },
    {
      "name": "greeter/zh",
      "type": "ns::Zh",
      "base_class_type": "ns::Base"
    }
  ]
})";

TEST(PluginManifest, ParsesFullManifest)
{
  const PluginManifest manifest = PluginManifest::fromJson(kValidManifest, "test.plugin.json");

  EXPECT_EQ(1, manifest.schemaVersion());
  EXPECT_EQ("my_plugins", manifest.libraryPath());
  EXPECT_EQ("pkg", manifest.libraryName());
  EXPECT_EQ("1.2.3", manifest.libraryVersion());
  EXPECT_EQ("test.plugin.json", manifest.manifestPath());

  ASSERT_EQ(2u, manifest.plugins().size());
  const auto & en = manifest.plugins()[0];
  EXPECT_EQ("greeter/en", en.lookup_name);
  EXPECT_EQ("ns::En", en.derived_class);
  EXPECT_EQ("ns::Base", en.base_class);
  EXPECT_EQ("英文问候", en.description);
  EXPECT_EQ("my_plugins", en.library_path);
  EXPECT_EQ("pkg", en.library_name);
  EXPECT_EQ("1.2.3", en.library_version);
  ASSERT_EQ(1u, en.dependencies.size());
  EXPECT_EQ("greeter/base", en.dependencies[0]);
  EXPECT_EQ("test.plugin.json", en.manifest_path);

  const auto & zh = manifest.plugins()[1];
  EXPECT_EQ("greeter/zh", zh.lookup_name);
  EXPECT_TRUE(zh.dependencies.empty());
  EXPECT_TRUE(zh.description.empty());
}

TEST(PluginManifest, DefaultsLibraryNameFromPath)
{
  const PluginManifest manifest = PluginManifest::fromJson(R"({
    "schema_version": 1,
    "library": { "path": "libmy_plugins.so" },
    "plugins": []
  })");
  EXPECT_EQ("libmy_plugins", manifest.libraryName());
  EXPECT_TRUE(manifest.libraryVersion().empty());
  EXPECT_TRUE(manifest.plugins().empty());
}

TEST(PluginManifest, InProcessPluginEmptyPath)
{
  const PluginManifest manifest = PluginManifest::fromJson(R"({
    "schema_version": 1,
    "library": { "path": "" },
    "plugins": [
      { "name": "local", "type": "LocalImpl", "base_class_type": "Base" }
    ]
  })");
  EXPECT_EQ("", manifest.libraryPath());
  ASSERT_EQ(1u, manifest.plugins().size());
  EXPECT_EQ("", manifest.plugins()[0].library_path);
}

TEST(PluginManifest, SchemaVersionErrors)
{
  // 缺失
  // Missing
  EXPECT_THROW(
    PluginManifest::fromJson(R"({"library": {"path": "x"}, "plugins": []})"),
    ManifestFormatException);
  // 类型不符
  // Wrong type
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": "1", "library": {"path": "x"}, "plugins": []})"),
    ManifestFormatException);
  // 版本不支持
  // Unsupported version
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": 2, "library": {"path": "x"}, "plugins": []})"),
    ManifestFormatException);
}

TEST(PluginManifest, RequiredFieldErrors)
{
  // 缺 library
  // Missing library
  EXPECT_THROW(
    PluginManifest::fromJson(R"({"schema_version": 1, "plugins": []})"),
    ManifestFormatException);
  // 缺 library.path
  // Missing library.path
  EXPECT_THROW(
    PluginManifest::fromJson(R"({"schema_version": 1, "library": {}, "plugins": []})"),
    ManifestFormatException);
  // 缺 plugins
  // Missing plugins
  EXPECT_THROW(
    PluginManifest::fromJson(R"({"schema_version": 1, "library": {"path": "x"}})"),
    ManifestFormatException);
  // 缺 plugins[].name
  // Missing plugins[].name
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": 1, "library": {"path": "x"},
          "plugins": [{"type": "T", "base_class_type": "B"}]})"),
    ManifestFormatException);
  // 缺 plugins[].type
  // Missing plugins[].type
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": 1, "library": {"path": "x"},
          "plugins": [{"name": "n", "base_class_type": "B"}]})"),
    ManifestFormatException);
  // 缺 plugins[].base_class_type
  // Missing plugins[].base_class_type
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": 1, "library": {"path": "x"},
          "plugins": [{"name": "n", "type": "T"}]})"),
    ManifestFormatException);
}

TEST(PluginManifest, InvalidValues)
{
  const auto make = [](const std::string & plugins_json) {
      return R"({"schema_version": 1, "library": {"path": "x"}, "plugins": )" +
             plugins_json + "}";
    };

  // 非法查找名（含空格）
  // Invalid lookup name (contains a space)
  EXPECT_THROW(
    PluginManifest::fromJson(make(R"([{"name": "a b", "type": "T", "base_class_type": "B"}])")),
    ManifestFormatException);
  // 空类型名
  // Empty type name
  EXPECT_THROW(
    PluginManifest::fromJson(make(R"([{"name": "n", "type": "", "base_class_type": "B"}])")),
    ManifestFormatException);
  // 查找名重复
  // Duplicate lookup name
  EXPECT_THROW(
    PluginManifest::fromJson(
      make(
        R"([{"name": "dup", "type": "T1", "base_class_type": "B"},
            {"name": "dup", "type": "T2", "base_class_type": "B"}])")),
    ManifestFormatException);
  // dependencies 类型不符
  // dependencies has the wrong type
  EXPECT_THROW(
    PluginManifest::fromJson(
      make(R"([{"name": "n", "type": "T", "base_class_type": "B", "dependencies": "x"}])")),
    ManifestFormatException);
  // dependencies 元素不是字符串
  // A dependencies element is not a string
  EXPECT_THROW(
    PluginManifest::fromJson(
      make(R"([{"name": "n", "type": "T", "base_class_type": "B", "dependencies": [1]}])")),
    ManifestFormatException);
  // plugins 不是数组
  // plugins is not an array
  EXPECT_THROW(
    PluginManifest::fromJson(
      R"({"schema_version": 1, "library": {"path": "x"}, "plugins": {}})"),
    ManifestFormatException);
}

TEST(PluginManifest, JsonSyntaxErrorPropagates)
{
  EXPECT_THROW(
    PluginManifest::fromJson(R"({"schema_version": 1, )"),
    JsonParseException);
}

TEST(PluginManifest, FromFile)
{
  const std::filesystem::path path =
    std::filesystem::temp_directory_path() / "pluginkit_manifest_from_file_test.plugin.json";
  {
    std::ofstream stream(path, std::ios::binary);
    ASSERT_TRUE(stream.good());
    stream << kValidManifest;
  }
  const PluginManifest manifest = PluginManifest::fromFile(path);
  EXPECT_EQ(2u, manifest.plugins().size());
  EXPECT_FALSE(manifest.manifestPath().empty());
  std::filesystem::remove(path);

  EXPECT_THROW(
    PluginManifest::fromFile(
      std::filesystem::temp_directory_path() / "definitely_missing_manifest_xyz.plugin.json"),
    ManifestFormatException);
}

}  // namespace
