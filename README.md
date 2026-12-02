# pluginkit-cxx

通用 C++ 动态插件库：使用 JSON 清单发现插件，以类型安全的方式在运行时创建实例。

`pluginkit` 的定位类似 ROS 生态中的 `pluginlib`，但完全独立于 ROS；JSON 解析、动态库加载、插件注册与生命周期管理均为本仓库自研实现，不依赖第三方运行时库。当前版本为 `0.1.0`。

## 特性

- **JSON 清单**：使用 `*.plugin.json` 描述动态库及插件类，替代 XML 清单。
- **类型安全**：`ClassLoader<T>` 按基类管理插件，注册侧编译期校验，创建时校验基类与构造参数签名。
- **RAII 生命周期**：`shared_ptr` / `unique_ptr` 自定义 deleter 自动释放库引用计数，引用计数归零时卸载动态库。
- **跨平台**：支持 Windows、Linux、macOS，分别使用 `LoadLibrary` / `dlopen` 等平台 API。
- **每库独立注册表**：插件库隐藏普通符号，仅导出固定的 C 注册表访问函数，规避跨 DSO 静态区隔离问题。
- **宿主内建插件**：清单中 `library.path` 为空字符串时，插件可直接在宿主进程内注册。
- **线程安全**：查询接口使用共享锁，创建、加载和刷新使用独占锁。
- **内置工具**：提供 `pluginkit_list_plugins` 命令行工具，用于查看发现的清单与插件。
- **零第三方运行时依赖**：POSIX 平台依赖系统 `libdl`，无 JSON 或插件框架外部依赖。

## 目录结构

```text
.
├── CMakeLists.txt              # 库、工具、测试与安装规则
├── cmake/                      # find_package 配置与插件工程集成宏
├── docs/design.md              # 设计文档
├── examples/                   # 独立示例工程
│   ├── greeter/                # 插件库示例
│   └── host/                   # 宿主程序示例
├── include/pluginkit/          # 公共头文件
├── src/                        # 库实现
├── test/                       # GoogleTest 测试与测试插件
├── tools/                      # pluginkit_list_plugins
└── LICENSE                     # MIT 许可证
```

## 环境要求

| 要求 | 说明 |
|---|---|
| CMake | 3.20 或更高版本 |
| C++ 标准 | C++20，由 `pluginkit::pluginkit` 目标向外传播 |
| 编译器 | MSVC、GCC、Clang |
| 操作系统 | Windows、Linux、macOS |
| 测试依赖 | GoogleTest；系统未安装时通过 FetchContent 获取 v1.14.0 |
| 系统库 | POSIX 平台链接系统 `libdl`（由 CMake 自动处理） |

## 构建与安装

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPLUGINKIT_BUILD_TESTS=ON \
  -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build --config Release
ctest --test-dir build --output-on-failure
cmake --install build --config Release --prefix <install-prefix>
```

构建选项：

| 选项 | 默认值 | 说明 |
|---|---|---|
| `PLUGINKIT_BUILD_TESTS` | 顶层构建时为 `ON`，作为子工程时为 `OFF` | 构建测试 |
| `PLUGINKIT_BUILD_TOOLS` | `ON` | 构建 `pluginkit_list_plugins` |

安装后可通过 `find_package(pluginkit 0.1 REQUIRED)` 使用导出目标 `pluginkit::pluginkit`。

## 快速开始

下面的示例实现两个 `Greeter` 插件：默认构造的 `EnglishGreeter`，以及带构造参数的 `LoudGreeter`。

### 1. 定义共享基类

```cpp
// greeter_base.hpp
#pragma once

#include <string>

namespace examples
{

class Greeter
{
public:
  virtual ~Greeter() = default;
  virtual std::string greet() const = 0;
};

}  // namespace examples
```

插件库与宿主必须共享同一个基类头文件；基类需要虚析构函数。

### 2. 在插件库中注册类

```cpp
// greeter_plugins.cpp
#include <string>
#include <utility>

#include "greeter_base.hpp"
#include "pluginkit/register_macro.hpp"

namespace examples
{

class EnglishGreeter : public Greeter
{
public:
  std::string greet() const override {return "Hello";}
};

class LoudGreeter : public Greeter
{
public:
  explicit LoudGreeter(std::string suffix)
  : suffix_(std::move(suffix)) {}

  std::string greet() const override {return "HELLO" + suffix_;}

private:
  std::string suffix_;
};

}  // namespace examples

PLUGINKIT_EXPORT_CLASS(examples::EnglishGreeter, examples::Greeter)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(examples::LoudGreeter, examples::Greeter, (std::string))
```

可用注册宏：

```cpp
PLUGINKIT_EXPORT_CLASS(Derived, Base)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(Derived, Base, (Arg1, Arg2))
PLUGINKIT_EXPORT_CLASS_MULTI_BASE(Derived, (Base1, Base2))
```

多基类宏支持 1 到 8 个基类。头文件会自动生成注册表访问函数 `pluginkit_get_meta_object_registry`。

### 3. 编写插件清单

```json
{
  "schema_version": 1,
  "library": {
    "path": "greeter_plugins",
    "name": "greeter_plugins",
    "version": "1.0.0"
  },
  "plugins": [
    {
      "name": "greeter/en",
      "type": "examples::EnglishGreeter",
      "base_class_type": "examples::Greeter",
      "description": "English greeter"
    },
    {
      "name": "greeter/loud",
      "type": "examples::LoudGreeter",
      "base_class_type": "examples::Greeter",
      "description": "Loud greeter (with constructor arguments)",
      "dependencies": ["greeter/en"]
    }
  ]
}
```

其中 `name` 是宿主创建实例时使用的查找名；`type` 和 `base_class_type` 必须是与注册时一致的 C++ 全限定类型名。`dependencies` 仅作为元数据暴露，不会自动加载依赖插件。

### 4. 构建插件库

```cmake
find_package(pluginkit 0.1 REQUIRED)

add_library(greeter_plugins SHARED src/greeter_plugins.cpp)
target_include_directories(greeter_plugins PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

pluginkit_export_plugin_description_file(greeter_plugins greeter.plugin.json)

install(TARGETS greeter_plugins
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)
```

`pluginkit_export_plugin_description_file` 会校验目标与清单、链接 `pluginkit::pluginkit`、隐藏插件库符号，并将清单安装到 `share/pluginkit`。

### 5. 在宿主中创建实例

```cpp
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

    for (const std::string & name : loader.getDeclaredClasses()) {
      std::printf("  - %s (%s)\n", name.c_str(), loader.getClassType(name).c_str());
    }

    auto english = loader.createSharedInstance("greeter/en");
    auto loud = loader.createSharedInstance("greeter/loud", std::string("!"));

    std::printf("greeter/en -> %s\n", english->greet().c_str());
    std::printf("greeter/loud -> %s\n", loud->greet().c_str());
    return 0;
  } catch (const pluginkit::PluginkitException & e) {
    std::printf("Error: %s\n", e.what());
    return 1;
  }
}
```

宿主需要链接：

```cmake
target_link_libraries(greeter_host PRIVATE pluginkit::pluginkit)
```

更多可运行代码见 [`examples/`](examples/)。

### 运行内置示例

```bash
cmake -S examples -B build-examples \
  -DCMAKE_PREFIX_PATH=<install-prefix>
cmake --build build-examples --config Release
cmake --install build-examples --config Release --prefix <example-prefix>
```

然后运行宿主并显式传入清单：

```bash
# Linux/macOS
<example-prefix>/bin/greeter_host \
  <example-prefix>/share/pluginkit/greeter.plugin.json

# Windows PowerShell
<example-prefix>\bin\greeter_host.exe `
  <example-prefix>\share\pluginkit\greeter.plugin.json
```

## 清单发现与库路径解析

`ClassLoader<T>` 按以下顺序发现 `*.plugin.json`：

1. 构造函数显式传入的路径：文件直接加入，目录进行非递归扫描。
2. `ClassLoader<T>::Options::search_paths` 中配置的额外搜索目录。
3. 环境变量 `PLUGINKIT_PLUGIN_PATH`，Windows 用 `;`，POSIX 用 `:` 分隔。
4. 默认目录：可执行文件所在目录、当前工作目录、`<exe_dir>/../share/pluginkit`。

目录扫描结果按文件名排序并去重。不同清单中出现相同查找名时，后发现的声明会覆盖先前的声明，并输出告警日志。

`library.path` 的语义：

| 取值 | 行为 |
|---|---|
| 相对名，如 `greeter_plugins` | 按平台补全为 `libgreeter_plugins.so` / `greeter_plugins.dll` / `libgreeter_plugins.dylib`，并在清单目录、当前目录、可执行文件目录及相邻 `lib`、`bin` 目录中查找 |
| 绝对路径 | 直接使用 |
| 空字符串 `""` | 宿主内建插件，不加载动态库 |

宿主内建插件的清单可通过 `pluginkit_export_in_process_plugin_manifest(<manifest>)` 安装；宿主可执行文件需要导出注册表访问符号，在 POSIX 上应设置 `ENABLE_EXPORTS ON`。

## 核心 API

| 头文件 | 主要内容 | 用途 |
|---|---|---|
| `pluginkit/class_loader.hpp` | `ClassLoader<T>` | 面向应用的类型安全插件发现与实例化 |
| `pluginkit/multi_library_class_loader.hpp` | `MultiLibraryClassLoader` | 多库注册、引用计数与工厂查询 |
| `pluginkit/plugin_manifest.hpp` | `PluginManifest` | 解析 `*.plugin.json` |
| `pluginkit/manifest_locator.hpp` | `ManifestLocator` | 查找清单、解析可执行文件路径与环境变量 |
| `pluginkit/register_macro.hpp` | 插件导出宏 | 在插件库中注册类并生成注册表访问函数 |
| `pluginkit/meta_object.hpp` | `MetaObject` | 类型擦除工厂与构造参数签名校验 |
| `pluginkit/shared_library.hpp` | `SharedLibrary` | RAII 动态库句柄与符号解析 |
| `pluginkit/json.hpp` | `json::Value`、`json::parse` | 内置只读 JSON DOM 与严格 RFC 8259 解析器 |
| `pluginkit/exceptions.hpp` | `PluginkitException` 及子类 | 结构化错误处理 |
| `pluginkit/logger.hpp` | `Logger`、`setLogger` | 可替换日志实现；`PLUGINKIT_DEBUG=1` 开启 Debug 日志 |

`ClassLoader<T>` 常用接口：

```cpp
// 创建实例
loader.createSharedInstance("greeter/en");
loader.createUniqueInstance("greeter/en");
loader.createUnmanagedInstance("greeter/en");

// 查询声明
loader.getDeclaredClasses();
loader.getClassType("greeter/en");
loader.getClassDescription("greeter/en");
loader.getClassLibraryPath("greeter/en");
loader.getPluginManifestPath("greeter/en");
loader.getClassDependencies("greeter/en");

// 生命周期
loader.loadLibraryForClass("greeter/en");
loader.unloadLibraryForClass("greeter/en");
loader.refreshDeclaredClasses();
```

优先使用 `createSharedInstance` 或 `createUniqueInstance`；`createUnmanagedInstance` 返回裸指针，调用方必须保证在对应库卸载前销毁对象。

## 命令行工具

```text
pluginkit_list_plugins [--verbose|-v] [--help|-h] [search_dir...]
```

该工具按发现顺序列出清单、库信息和插件信息；`--verbose` 会额外显示搜索路径、清单绝对路径和解析后的库路径。返回码 `0` 表示成功，`1` 表示存在清单解析失败。

## 测试

测试使用 GoogleTest；系统未安装时会自动从 GitHub 获取 v1.14.0。测试覆盖 JSON 解析、日志、动态库、清单、发现规则、多库加载、类加载器与宿主内建插件，并包含 CLI 冒烟测试。

```bash
cmake -S . -B build -DPLUGINKIT_BUILD_TESTS=ON -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## 使用注意事项

- 插件与宿主应使用一致的 C++ 标准库实现；Windows 上还需保持一致的 CRT 选项（`/MD` 或 `/MT`）。
- 结构体布局相关编译选项（对齐、RTTI 等）应保持一致。
- 跨动态库不比较 `type_info` 指针，库内部使用 `typeid` 名称字符串进行类型匹配。
- v0.1 尚不承诺 ABI 稳定；插件与宿主应配套构建。
- 当前不提供热重载、单例插件语义或进程间通信。

完整设计说明、ABI 契约与路线图见 [`docs/design.md`](docs/design.md)。

## 许可证

本项目使用 [MIT 许可证](LICENSE)。
