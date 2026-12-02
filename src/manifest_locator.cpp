#include "pluginkit/manifest_locator.hpp"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "pluginkit/logger.hpp"

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#else
#  include <unistd.h>
#endif

namespace pluginkit
{

namespace fs = std::filesystem;

namespace
{

constexpr std::string_view kManifestSuffix = ".plugin.json";
constexpr const char * kPluginPathEnv = "PLUGINKIT_PLUGIN_PATH";

bool hasManifestSuffix(const fs::path & path)
{
  const std::string name = path.filename().string();
  return name.size() > kManifestSuffix.size() &&
         name.compare(name.size() - kManifestSuffix.size(), kManifestSuffix.size(),
                      kManifestSuffix) == 0;
}

/// 文件扩展检查（*.plugin.json 本身以 .json 结尾，这里精确匹配工具函数保留入口）
/// File-suffix check entry point (*.plugin.json itself ends with .json, so this helper keeps exact matching)
std::vector<fs::path> scanDirectory(const fs::path & directory)
{
  std::vector<fs::path> manifests;
  std::error_code error;
  if (!fs::is_directory(directory, error)) {
    return manifests;
  }
  for (fs::directory_iterator it(directory, error), end; !error && it != end;
    it.increment(error))
  {
    const fs::path & entry = it->path();
    std::error_code type_error;
    if (it->is_regular_file(type_error) && hasManifestSuffix(entry)) {
      manifests.push_back(entry);
    }
  }
  // 目录遍历顺序未定义，排序保证发现顺序确定性
  // Directory iteration order is unspecified; sorting makes discovery order deterministic
  std::sort(manifests.begin(), manifests.end());
  return manifests;
}

std::vector<fs::path> splitPathList(std::string_view value)
{
#if defined(_WIN32)
  constexpr char kSeparator = ';';
#else
  constexpr char kSeparator = ':';
#endif
  std::vector<fs::path> paths;
  std::size_t start = 0;
  while (start <= value.size()) {
    const std::size_t end = value.find(kSeparator, start);
    const std::string_view item =
      value.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
    if (!item.empty()) {
      paths.emplace_back(item);
    }
    if (end == std::string_view::npos) {
      break;
    }
    start = end + 1;
  }
  return paths;
}

}  // namespace

std::vector<fs::path> ManifestLocator::findManifests(
  const std::vector<fs::path> & explicit_paths,
  const std::vector<fs::path> & extra_search_dirs)
{
  std::vector<fs::path> result;
  std::set<std::string> seen;

  const auto add_file = [&result, &seen](const fs::path & file) {
      std::error_code error;
      const fs::path absolute = fs::absolute(file, error).lexically_normal();
      if (error) {
        return;
      }
      if (seen.insert(absolute.string()).second) {
        result.push_back(absolute);
      }
    };

  const auto scan_dir = [&add_file](const fs::path & directory) {
      for (const fs::path & manifest : scanDirectory(directory)) {
        add_file(manifest);
      }
    };

  // 1. 显式路径
  // 1. Explicit paths
  for (const fs::path & path : explicit_paths) {
    std::error_code error;
    if (fs::is_directory(path, error)) {
      scan_dir(path);
    } else if (fs::is_regular_file(path, error)) {
      add_file(path);
    } else {
      detail::log(LogLevel::Warn, "Manifest path does not exist, skipped: " + path.string());
    }
  }

  // 2. 额外搜索目录
  // 2. Extra search directories
  for (const fs::path & directory : extra_search_dirs) {
    scan_dir(directory);
  }

  // 3. 环境变量
  // 3. Environment variable
  for (const fs::path & directory : environmentSearchDirs()) {
    scan_dir(directory);
  }

  // 4. 默认目录
  // 4. Default directories
  const fs::path executable = executablePath();
  if (!executable.empty()) {
    const fs::path exe_dir = executable.parent_path();
    scan_dir(exe_dir);
    scan_dir(exe_dir / ".." / "share" / "pluginkit");
  }
  std::error_code cwd_error;
  const fs::path cwd = fs::current_path(cwd_error);
  if (!cwd_error) {
    scan_dir(cwd);
  }

  detail::log(
    LogLevel::Debug,
    "Discovered plugin manifests: " + std::to_string(result.size()));
  return result;
}

std::vector<fs::path> ManifestLocator::environmentSearchDirs()
{
  const char * value = std::getenv(kPluginPathEnv);
  if (value == nullptr) {
    return {};
  }
  return splitPathList(value);
}

fs::path ManifestLocator::executablePath()
{
#if defined(_WIN32)
  std::vector<wchar_t> buffer(MAX_PATH);
  while (true) {
    const DWORD length =
      GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0) {
      return {};
    }
    if (length < buffer.size()) {
      return fs::path(std::wstring(buffer.data(), length));
    }
    buffer.resize(buffer.size() * 2);
  }
#elif defined(__APPLE__)
  std::uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::vector<char> buffer(size + 1, '\0');
  if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
    return {};
  }
  std::error_code error;
  const fs::path resolved = fs::weakly_canonical(fs::path(buffer.data()), error);
  return error ? fs::path(buffer.data()) : resolved;
#else
  std::error_code error;
  const fs::path executable = fs::read_symlink("/proc/self/exe", error);
  return error ? fs::path() : executable;
#endif
}

}  // namespace pluginkit
