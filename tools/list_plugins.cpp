// pluginkit_list_plugins：列出环境中发现的插件清单与插件信息
// pluginkit_list_plugins: list the plugin manifests discovered in the environment and their plugins
//
// 用法：pluginkit_list_plugins [--verbose] [search_dir...]
// Usage: pluginkit_list_plugins [--verbose] [search_dir...]
//   默认输出：按清单分组列出库信息与插件（查找名/类型/基类/描述/依赖）
//   Default output: library info and plugins grouped by manifest (lookup name/type/base/description/dependencies)
//   --verbose：附加搜索路径、清单绝对路径、库路径解析结果
//   --verbose: additionally shows search paths, absolute manifest paths and resolved library paths
// 返回码：0 成功；1 有清单解析失败
// Exit code: 0 on success; 1 when any manifest fails to parse

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "pluginkit/class_loader.hpp"  // detail::resolveLibraryPath
#include "pluginkit/exceptions.hpp"
#include "pluginkit/manifest_locator.hpp"
#include "pluginkit/plugin_manifest.hpp"

namespace
{

namespace fs = std::filesystem;

void printUsage()
{
  std::printf(
    "Usage: pluginkit_list_plugins [--verbose] [search_dir...]\n"
    "\n"
    "List the *.plugin.json manifests discovered in the environment and the plugins\n"
    "declared in them.\n"
    "\n"
    "  --verbose, -v   show search paths, absolute manifest paths and resolved library paths\n"
    "  --help, -h      show this help\n"
    "\n"
    "Search order: explicit dirs > PLUGINKIT_PLUGIN_PATH > default dirs\n"
    "(executable dir, current dir, <exe_dir>/../share/pluginkit)\n");
}

std::string joinDirs(const std::vector<fs::path> & dirs)
{
  std::string text;
  for (const fs::path & dir : dirs) {
    if (!text.empty()) {
      text += ", ";
    }
    text += dir.string();
  }
  return text.empty() ? std::string("<none>") : text;
}

void printManifest(const fs::path & manifest_path, bool verbose)
{
  const pluginkit::PluginManifest manifest = pluginkit::PluginManifest::fromFile(manifest_path);

  std::printf("Manifest: %s\n",
    verbose ? manifest_path.string().c_str()
            : manifest_path.filename().string().c_str());
  std::string library_line = "  Library: ";
  library_line += manifest.libraryName();
  library_line += " (";
  library_line += manifest.libraryPath().empty() ? "<in-process>" : manifest.libraryPath();
  if (!manifest.libraryVersion().empty()) {
    library_line += ", v" + manifest.libraryVersion();
  }
  library_line += ")";
  std::printf("%s\n", library_line.c_str());

  if (verbose && !manifest.libraryPath().empty()) {
    try {
      const std::string resolved = pluginkit::detail::resolveLibraryPath(
        manifest.libraryPath(), manifest_path.string());
      std::printf("  Resolved library path: %s\n", resolved.c_str());
    } catch (const pluginkit::LibraryLoadException & e) {
      std::printf("  [warning] %s\n", e.what());
    }
  }

  for (const pluginkit::PluginDesc & desc : manifest.plugins()) {
    std::printf(
      "  - %s  [base class %s]\n", desc.lookup_name.c_str(), desc.base_class.c_str());
    std::printf("      type: %s\n", desc.derived_class.c_str());
    if (!desc.description.empty()) {
      std::printf("      description: %s\n", desc.description.c_str());
    }
    if (!desc.dependencies.empty()) {
      std::string dependencies;
      for (const std::string & name : desc.dependencies) {
        if (!dependencies.empty()) {
          dependencies += ", ";
        }
        dependencies += name;
      }
      std::printf("      dependencies: %s\n", dependencies.c_str());
    }
  }
}

}  // namespace

int main(int argc, char ** argv)
{
  bool verbose = false;
  std::vector<fs::path> search_dirs;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    if (argument == "--verbose" || argument == "-v") {
      verbose = true;
    } else if (argument == "--help" || argument == "-h") {
      printUsage();
      return 0;
    } else {
      search_dirs.emplace_back(argument);
    }
  }

  if (verbose) {
    std::printf("Explicit search dirs: %s\n", joinDirs(search_dirs).c_str());
    std::printf(
      "Environment variable PLUGINKIT_PLUGIN_PATH: %s\n",
      joinDirs(pluginkit::ManifestLocator::environmentSearchDirs()).c_str());
    std::printf("Executable: %s\n", pluginkit::ManifestLocator::executablePath().string().c_str());
    std::printf("\n");
  }

  const std::vector<fs::path> manifests =
    pluginkit::ManifestLocator::findManifests({}, search_dirs);
  if (manifests.empty()) {
    std::printf("No *.plugin.json manifest found\n");
    return 0;
  }

  int failed = 0;
  for (const fs::path & manifest_path : manifests) {
    try {
      printManifest(manifest_path, verbose);
    } catch (const pluginkit::PluginkitException & e) {
      ++failed;
      std::printf(
        "[error] failed to parse manifest: %s\n  %s\n",
        manifest_path.string().c_str(), e.what());
    }
    std::printf("\n");
  }

  std::printf("Discovered %zu manifest(s), %d failed\n", manifests.size(), failed);
  return failed == 0 ? 0 : 1;
}
