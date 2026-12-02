// 示例宿主应用：发现插件、列出、创建实例
// Example host application: discover plugins, list them, create instances
//
// 用法：
// Usage:
//   greeter_host [manifest_path]
// 未指定清单路径时按默认搜索顺序发现（PLUGINKIT_PLUGIN_PATH / 安装目录等）
// Without a manifest path, discovery follows the default search order (PLUGINKIT_PLUGIN_PATH / install dirs, etc.)

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "greeter_base.hpp"
#include "pluginkit/class_loader.hpp"
#include "pluginkit/exceptions.hpp"

int main(int argc, char ** argv)
{
  std::vector<std::filesystem::path> manifests;
  if (argc > 1) {
    manifests.emplace_back(argv[1]);
  }

  try {
    pluginkit::ClassLoader<examples::Greeter> loader("examples::Greeter", manifests);

    const std::vector<std::string> classes = loader.getDeclaredClasses();
    std::printf("Discovered %zu Greeter plugin(s):\n", classes.size());
    for (const std::string & name : classes) {
      std::printf(
        "  - %s (%s) %s\n", name.c_str(), loader.getClassType(name).c_str(),
        loader.getClassDescription(name).c_str());
    }

    auto english = loader.createSharedInstance("greeter/en");
    std::printf("greeter/en -> %s\n", english->greet().c_str());

    auto loud = loader.createSharedInstance("greeter/loud", std::string("!"));
    std::printf("greeter/loud -> %s\n", loud->greet().c_str());
    return 0;
  } catch (const pluginkit::PluginkitException & e) {
    std::printf("Error: %s\n", e.what());
    return 1;
  }
}
