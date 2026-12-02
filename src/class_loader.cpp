#include "pluginkit/class_loader.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/logger.hpp"

namespace pluginkit
{
namespace detail
{

namespace
{

namespace fs = std::filesystem;

/// 平台命名变体：原名 + 前缀/后缀组合
/// Platform naming variants: the raw name plus prefix/suffix combinations
std::vector<std::string> platformNameVariants(const std::string & file_name)
{
  std::vector<std::string> names{file_name};
#if defined(_WIN32)
  names.push_back(file_name + ".dll");
  names.push_back("lib" + file_name + ".dll");
#elif defined(__APPLE__)
  names.push_back("lib" + file_name + ".dylib");
  names.push_back(file_name + ".dylib");
#else
  names.push_back("lib" + file_name + ".so");
  names.push_back(file_name + ".so");
#endif
  return names;
}

}  // namespace

std::string resolveLibraryPath(
  const std::string & declared_path, const std::string & manifest_path)
{
  if (declared_path.empty()) {
    return {};  // 宿主内建插件 / in-process plugin
  }
  const fs::path declared(declared_path);
  std::error_code error;
  if (declared.is_absolute()) {
    return declared.lexically_normal().string();
  }

  // 候选目录：清单所在目录 → 当前工作目录 → 可执行文件相邻目录（安装布局）
  // Candidate directories: manifest directory -> current working directory ->
  // directories adjacent to the executable (install layout)
  std::vector<fs::path> search_dirs;
  if (!manifest_path.empty()) {
    search_dirs.push_back(fs::path(manifest_path).parent_path());
  }
  search_dirs.emplace_back();  // 相对当前工作目录 / relative to the current working directory
  const fs::path executable = ManifestLocator::executablePath();
  if (!executable.empty()) {
    const fs::path exe_dir = executable.parent_path();
    search_dirs.push_back(exe_dir);
    search_dirs.push_back(exe_dir / ".." / "lib");
    search_dirs.push_back(exe_dir / ".." / "bin");
  }

  const std::vector<std::string> variants =
    platformNameVariants(declared.filename().string());
  std::vector<std::string> tried;
  for (const fs::path & directory : search_dirs) {
    for (const std::string & variant : variants) {
      const fs::path candidate = directory / declared.parent_path() / variant;
      tried.push_back(candidate.string());
      error.clear();
      if (fs::exists(candidate, error) && !error) {
        const fs::path absolute = fs::absolute(candidate, error).lexically_normal();
        if (!error) {
          detail::log(
            LogLevel::Debug,
            "Resolved plugin library path: " + declared_path + " -> " + absolute.string());
          return absolute.string();
        }
      }
    }
  }

  std::string message = "Unable to resolve plugin library path: \"" + declared_path + "\"";
  if (!manifest_path.empty()) {
    message += " (manifest " + manifest_path + ")";
  }
  message += "; tried:";
  for (const std::string & candidate : tried) {
    message += "\n  - " + candidate;
  }
  throw LibraryLoadException(message);
}

}  // namespace detail
}  // namespace pluginkit
