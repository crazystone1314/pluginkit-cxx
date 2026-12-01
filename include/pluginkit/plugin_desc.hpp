#ifndef PLUGINKIT__PLUGIN_DESC_HPP_
#define PLUGINKIT__PLUGIN_DESC_HPP_

#include <string>
#include <vector>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 单个插件的描述信息（对应清单 plugins[] 的一个条目）
struct PLUGINKIT_PUBLIC PluginDesc
{
  /// 查找名（清单 plugins[].name）
  std::string lookup_name;
  /// 派生类全限定名（清单 plugins[].type）
  std::string derived_class;
  /// 基类全限定名（清单 plugins[].base_class_type）
  std::string base_class;
  /// 描述文本（可空）
  std::string description;
  /// 库逻辑名（清单 library.name，缺省取 library.path 文件名部分）
  std::string library_name;
  /// 库路径（清单 library.path；空串表示宿主内建插件）
  std::string library_path;
  /// 库版本（清单 library.version，可空）
  std::string library_version;
  /// 依赖的其他插件查找名（仅元数据，不自动加载）
  std::vector<std::string> dependencies;
  /// 清单文件路径（发现时填充；内存解析时为空）
  std::string manifest_path;
};

}  // namespace pluginkit

#endif  // PLUGINKIT__PLUGIN_DESC_HPP_
