#ifndef PLUGINKIT__PLUGIN_MANIFEST_HPP_
#define PLUGINKIT__PLUGIN_MANIFEST_HPP_

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "pluginkit/plugin_desc.hpp"
#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// JSON 插件清单（*.plugin.json）的解析结果
///
/// 解析规则（设计文档 §3）：
/// - 根对象、schema_version（当前必须为 1）、library、plugins 必填
/// - library.path 必填字符串；空串表示宿主内建插件
/// - plugins[] 每项 name/type/base_class_type 必填，description/dependencies 可选
/// - 同一清单内查找名重复、字段类型不符、标识符非法均抛 ManifestFormatException
/// - JSON 语法错误抛 JsonParseException（含行列号）
/// - 未知字段忽略（向前兼容）
/// Parse result of a JSON plugin manifest (*.plugin.json)
///
/// Parsing rules (design document §3):
/// - Root object, schema_version (currently must be 1), library and plugins are required
/// - library.path is a required string; an empty string means an in-process plugin
/// - Each plugins[] entry requires name/type/base_class_type; description/dependencies are optional
/// - Duplicate lookup names within one manifest, field type mismatches and invalid identifiers
///   all throw ManifestFormatException
/// - JSON syntax errors throw JsonParseException (with line/column)
/// - Unknown fields are ignored (forward compatibility)
class PLUGINKIT_PUBLIC PluginManifest
{
public:
  /// 解析清单文本；manifest_path 用于错误消息与 PluginDesc::manifest_path
  /// Parse manifest text; manifest_path is used in error messages and PluginDesc::manifest_path
  static PluginManifest fromJson(
    std::string_view text, const std::string & manifest_path = "");

  /// 读取并解析清单文件；IO 失败或格式错误抛 ManifestFormatException
  /// Read and parse a manifest file; IO failures or format errors throw ManifestFormatException
  static PluginManifest fromFile(const std::filesystem::path & path);

  int schemaVersion() const noexcept {return schema_version_;}
  const std::string & libraryPath() const noexcept {return library_path_;}
  const std::string & libraryName() const noexcept {return library_name_;}
  const std::string & libraryVersion() const noexcept {return library_version_;}
  const std::vector<PluginDesc> & plugins() const noexcept {return plugins_;}
  const std::string & manifestPath() const noexcept {return manifest_path_;}

private:
  int schema_version_ = 0;
  std::string library_path_;
  std::string library_name_;
  std::string library_version_;
  std::vector<PluginDesc> plugins_;
  std::string manifest_path_;
};

}  // namespace pluginkit

#endif  // PLUGINKIT__PLUGIN_MANIFEST_HPP_
