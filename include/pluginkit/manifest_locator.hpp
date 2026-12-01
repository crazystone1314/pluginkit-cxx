#ifndef PLUGINKIT__MANIFEST_LOCATOR_HPP_
#define PLUGINKIT__MANIFEST_LOCATOR_HPP_

#include <filesystem>
#include <vector>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 插件清单发现器（设计文档 §3.6）
///
/// 按以下顺序收集 `*.plugin.json`（去重，保持顺序）：
/// 1. 显式路径：文件直接加入；目录非递归扫描
/// 2. 额外搜索目录（Options.search_paths）
/// 3. 环境变量 PLUGINKIT_PLUGIN_PATH（Windows ';' / POSIX ':' 分隔）
/// 4. 默认目录：可执行文件所在目录、当前工作目录、<exe_dir>/../share/pluginkit
///
/// 不存在的路径静默跳过（输出 Warn 日志），目录扫描结果按文件名排序保证确定性。
class PLUGINKIT_PUBLIC ManifestLocator
{
public:
  /// 收集清单文件绝对路径
  static std::vector<std::filesystem::path> findManifests(
    const std::vector<std::filesystem::path> & explicit_paths,
    const std::vector<std::filesystem::path> & extra_search_dirs = {});

  /// 当前进程可执行文件路径；无法获取时返回空
  static std::filesystem::path executablePath();

  /// 环境变量 PLUGINKIT_PLUGIN_PATH 中的搜索目录
  static std::vector<std::filesystem::path> environmentSearchDirs();
};

}  // namespace pluginkit

#endif  // PLUGINKIT__MANIFEST_LOCATOR_HPP_
