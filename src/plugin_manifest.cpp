#include "pluginkit/plugin_manifest.hpp"

#include <cctype>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/json.hpp"

namespace pluginkit
{

namespace
{

constexpr int kSupportedSchemaVersion = 1;

std::string displayPath(const std::string & manifest_path)
{
  return manifest_path.empty() ? std::string("<memory>") : manifest_path;
}

[[noreturn]] void fail(const std::string & manifest_path, const std::string & what)
{
  throw ManifestFormatException("Manifest " + displayPath(manifest_path) + ": " + what);
}

/// 取必填成员；缺失抛 ManifestFormatException（而非 JsonTypeException）
/// Fetch a required member; a missing key throws ManifestFormatException (not JsonTypeException)
const json::Value & requireMember(
  const json::Value & object, std::string_view key, const std::string & field,
  const std::string & manifest_path)
{
  if (!object.contains(key)) {
    fail(manifest_path, "missing required field " + field);
  }
  return object.at(key);
}

std::string requireString(
  const json::Value & object, std::string_view key, const std::string & field,
  const std::string & manifest_path)
{
  const json::Value & value = requireMember(object, key, field, manifest_path);
  if (!value.is_string()) {
    fail(manifest_path, field + " must be a string");
  }
  return value.as_string();
}

/// 可选字符串字段：缺失返回空串；存在但类型不符抛异常
/// Optional string field: an absent key returns an empty string; a present value of the wrong type throws
std::string optionalString(
  const json::Value & object, std::string_view key, const std::string & field,
  const std::string & manifest_path)
{
  if (!object.contains(key)) {
    return {};
  }
  const json::Value & value = object.at(key);
  if (!value.is_string()) {
    fail(manifest_path, field + " must be a string");
  }
  return value.as_string();
}

bool containsControlChars(std::string_view text)
{
  for (const char ch : text) {
    if (static_cast<unsigned char>(ch) < 0x20) {
      return true;
    }
  }
  return false;
}

/// 查找名校验：非空、无空白与控制字符（允许 字母/数字/_ . / - :）
/// Lookup-name validation: non-empty, no whitespace or control characters (letters/digits/_ . / - : allowed)
bool isValidLookupName(std::string_view name)
{
  if (name.empty()) {
    return false;
  }
  for (const char ch : name) {
    const unsigned char byte = static_cast<unsigned char>(ch);
    if (std::isalnum(byte) != 0 || ch == '_' || ch == '.' || ch == '/' || ch == '-' ||
      ch == ':')
    {
      continue;
    }
    return false;
  }
  return true;
}

/// 类型名校验：C++ 限定名或模板实例名（宽松：非空、无控制字符、首尾无空白）
/// Type-name validation: a C++ qualified or template-instantiation name
/// (lenient: non-empty, no control characters, no leading/trailing blanks)
bool isValidTypeName(std::string_view name)
{
  if (name.empty() || containsControlChars(name)) {
    return false;
  }
  return name.front() != ' ' && name.front() != '\t' &&
         name.back() != ' ' && name.back() != '\t';
}

/// 库路径校验：允许绝对/相对路径；空串表示宿主内建
/// Library path validation: absolute/relative paths allowed; an empty string means in-process
bool isValidLibraryPath(std::string_view path)
{
  return !containsControlChars(path);
}

}  // namespace

PluginManifest PluginManifest::fromJson(
  std::string_view text, const std::string & manifest_path)
{
  const json::Value root = json::parse(text);

  PluginManifest manifest;
  manifest.manifest_path_ = manifest_path;

  if (!root.is_object()) {
    fail(manifest_path, "root node must be an object");
  }

  // ---- schema_version ---- (required, must be 1)
  const json::Value & version_value =
    requireMember(root, "schema_version", "schema_version", manifest_path);
  if (!version_value.is_int()) {
    fail(manifest_path, "schema_version must be an integer");
  }
  const std::int64_t schema_version = version_value.as_int64();
  if (schema_version != kSupportedSchemaVersion) {
    fail(
      manifest_path,
      "unsupported schema_version: " + std::to_string(schema_version) +
      " (supported: " + std::to_string(kSupportedSchemaVersion) + ")");
  }
  manifest.schema_version_ = static_cast<int>(schema_version);

  // ---- library ----
  const json::Value & library_value =
    requireMember(root, "library", "library", manifest_path);
  if (!library_value.is_object()) {
    fail(manifest_path, "library must be an object");
  }
  manifest.library_path_ =
    requireString(library_value, "path", "library.path", manifest_path);
  if (!isValidLibraryPath(manifest.library_path_)) {
    fail(manifest_path, "library.path contains invalid characters");
  }
  manifest.library_name_ =
    optionalString(library_value, "name", "library.name", manifest_path);
  if (manifest.library_name_.empty() && !manifest.library_path_.empty()) {
    // 缺省取 path 文件名的主干部分
    // Default to the stem of the file name in path
    manifest.library_name_ =
      std::filesystem::path(manifest.library_path_).filename().stem().string();
  }
  manifest.library_version_ =
    optionalString(library_value, "version", "library.version", manifest_path);

  // ---- plugins ----
  const json::Value & plugins_value =
    requireMember(root, "plugins", "plugins", manifest_path);
  if (!plugins_value.is_array()) {
    fail(manifest_path, "plugins must be an array");
  }
  std::vector<std::string> lookup_names;
  lookup_names.reserve(plugins_value.size());
  for (std::size_t index = 0; index < plugins_value.size(); ++index) {
    const json::Value & entry = plugins_value[index];
    const std::string prefix = "plugins[" + std::to_string(index) + "]";
    if (!entry.is_object()) {
      fail(manifest_path, prefix + " must be an object");
    }

    PluginDesc desc;
    desc.lookup_name = requireString(entry, "name", prefix + ".name", manifest_path);
    desc.derived_class = requireString(entry, "type", prefix + ".type", manifest_path);
    desc.base_class =
      requireString(entry, "base_class_type", prefix + ".base_class_type", manifest_path);
    desc.description = optionalString(entry, "description", prefix + ".description", manifest_path);

    if (!isValidLookupName(desc.lookup_name)) {
      fail(manifest_path, prefix + ".name invalid lookup name: \"" + desc.lookup_name + "\"");
    }
    if (!isValidTypeName(desc.derived_class)) {
      fail(manifest_path, prefix + ".type invalid type name: \"" + desc.derived_class + "\"");
    }
    if (!isValidTypeName(desc.base_class)) {
      fail(
        manifest_path,
        prefix + ".base_class_type invalid type name: \"" + desc.base_class + "\"");
    }
    for (const std::string & name : lookup_names) {
      if (name == desc.lookup_name) {
        fail(manifest_path, "duplicate lookup name: \"" + desc.lookup_name + "\"");
      }
    }

    // dependencies（可选）：仅元数据
    // dependencies (optional): metadata only
    if (entry.contains("dependencies")) {
      const json::Value & dependencies_value = entry.at("dependencies");
      if (!dependencies_value.is_array()) {
        fail(manifest_path, prefix + ".dependencies must be an array");
      }
      desc.dependencies.reserve(dependencies_value.size());
      for (std::size_t dep_index = 0; dep_index < dependencies_value.size(); ++dep_index) {
        const json::Value & dependency = dependencies_value[dep_index];
        if (!dependency.is_string()) {
          fail(
            manifest_path,
            prefix + ".dependencies[" + std::to_string(dep_index) + "] must be a string");
        }
        if (!isValidLookupName(dependency.as_string())) {
          fail(
            manifest_path,
            prefix + ".dependencies[" + std::to_string(dep_index) +
            "] invalid lookup name: \"" + dependency.as_string() + "\"");
        }
        desc.dependencies.push_back(dependency.as_string());
      }
    }

    desc.library_name = manifest.library_name_;
    desc.library_path = manifest.library_path_;
    desc.library_version = manifest.library_version_;
    desc.manifest_path = manifest_path;

    lookup_names.push_back(desc.lookup_name);
    manifest.plugins_.push_back(std::move(desc));
  }

  return manifest;
}

PluginManifest PluginManifest::fromFile(const std::filesystem::path & path)
{
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    throw ManifestFormatException("unable to read manifest file: " + path.string());
  }
  const std::string text(
    (std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  return fromJson(text, path.lexically_normal().string());
}

}  // namespace pluginkit
