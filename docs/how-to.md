# pluginkit How-to

## 如何新增一个插件并在宿主中创建实例

1. 定义基类头文件 `include/demo/shape.hpp`：

```cpp
#pragma once

namespace demo
{

class Shape
{
public:
  virtual ~Shape() = default;
  virtual double area() const = 0;
};

}  // namespace demo
```

2. 实现并注册插件 `plugins/shape_plugins.cpp`：

```cpp
#include "demo/shape.hpp"
#include "pluginkit/register_macro.hpp"

namespace demo
{

class Circle : public Shape
{
public:
  double area() const override {return 3.14159;}
};

}  // namespace demo

PLUGINKIT_EXPORT_CLASS(demo::Circle, demo::Shape)
```

3. 添加 `plugins/shape.plugin.json`：

```json
{
  "schema_version": 1,
  "library": {
    "path": "shape_plugins",
    "name": "shape_plugins"
  },
  "plugins": [
    {
      "name": "demo/circle",
      "type": "demo::Circle",
      "base_class_type": "demo::Shape"
    }
  ]
}
```

4. 插件 CMake：

```cmake
find_package(pluginkit 0.1 REQUIRED)

add_library(shape_plugins SHARED plugins/shape_plugins.cpp)
target_include_directories(shape_plugins PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
pluginkit_export_plugin_description_file(shape_plugins plugins/shape.plugin.json)

install(TARGETS shape_plugins
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)
```

5. 宿主创建：

```cpp
pluginkit::ClassLoader<demo::Shape> loader("demo::Shape", {"path/to/shape.plugin.json"});
auto circle = loader.createSharedInstance("demo/circle");
double area = circle->area();
```

## 如何给插件传入构造参数

1. 声明构造函数：

```cpp
class Rectangle : public Shape
{
public:
  Rectangle(double width, double height)
  : width_(width), height_(height) {}

  double area() const override {return width_ * height_;}

private:
  double width_;
  double height_;
};
```

2. 注册参数类型：

```cpp
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(demo::Rectangle, demo::Shape, (double, double))
```

3. 添加清单条目：

```json
{
  "name": "demo/rectangle",
  "type": "demo::Rectangle",
  "base_class_type": "demo::Shape"
}
```

4. 创建实例：

```cpp
auto rectangle = loader.createSharedInstance("demo/rectangle", 2.0, 3.0);
```

## 如何把一个类注册到多个基类

1. 定义多个基类：

```cpp
class Shape
{
public:
  virtual ~Shape() = default;
  virtual double area() const = 0;
};

class Printable
{
public:
  virtual ~Printable() = default;
  virtual std::string print() const = 0;
};
```

2. 实现派生类：

```cpp
class Widget : public Shape, public Printable
{
public:
  double area() const override {return 1.0;}
  std::string print() const override {return "widget";}
};
```

3. 注册到多个基类：

```cpp
PLUGINKIT_EXPORT_CLASS_MULTI_BASE(demo::Widget, (demo::Shape, demo::Printable))
```

4. 为每个基类写一个清单条目：

```json
{
  "schema_version": 1,
  "library": {
    "path": "widget_plugins"
  },
  "plugins": [
    {
      "name": "demo/widget/shape",
      "type": "demo::Widget",
      "base_class_type": "demo::Shape"
    },
    {
      "name": "demo/widget/printable",
      "type": "demo::Widget",
      "base_class_type": "demo::Printable"
    }
  ]
}
```

5. 分别创建：

```cpp
pluginkit::ClassLoader<demo::Shape> shape_loader("demo::Shape", {"widget.plugin.json"});
pluginkit::ClassLoader<demo::Printable> print_loader("demo::Printable", {"widget.plugin.json"});

auto shape = shape_loader.createSharedInstance("demo/widget/shape");
auto printable = print_loader.createSharedInstance("demo/widget/printable");
```

## 如何注册宿主内建插件

1. 在宿主可执行文件源码中注册：

```cpp
// inproc_plugins.cpp
#include "demo/shape.hpp"
#include "pluginkit/register_macro.hpp"

namespace demo
{

class BuiltinShape : public Shape
{
public:
  double area() const override {return 42.0;}
};

}  // namespace demo

PLUGINKIT_EXPORT_CLASS(demo::BuiltinShape, demo::Shape)
```

2. 清单中把 `library.path` 设为空串：

```json
{
  "schema_version": 1,
  "library": {
    "path": "",
    "name": "in-process"
  },
  "plugins": [
    {
      "name": "demo/builtin",
      "type": "demo::BuiltinShape",
      "base_class_type": "demo::Shape"
    }
  ]
}
```

3. CMake：

```cmake
add_executable(my_host
  src/main.cpp
  src/inproc_plugins.cpp)

target_link_libraries(my_host PRIVATE pluginkit::pluginkit)
set_target_properties(my_host PROPERTIES ENABLE_EXPORTS ON)

pluginkit_export_in_process_plugin_manifest(inproc.plugin.json)

install(TARGETS my_host RUNTIME DESTINATION bin)
```

4. 宿主创建：

```cpp
pluginkit::ClassLoader<demo::Shape> loader("demo::Shape", {"inproc.plugin.json"});
auto builtin = loader.createSharedInstance("demo/builtin");
```

## 如何配置清单搜索路径

1. 构造 `ClassLoader` 时传显式文件和目录：

```cpp
pluginkit::ClassLoader<demo::Shape> loader(
  "demo::Shape",
  {"config/shape.plugin.json", "config"},
  {{std::filesystem::path{"plugins"}, std::filesystem::path{"extra"}}});
```

2. 启动前设置环境变量。

Windows PowerShell：

```powershell
$env:PLUGINKIT_PLUGIN_PATH = "C:\my_plugins;D:\more_plugins"
```

Linux / macOS：

```bash
export PLUGINKIT_PLUGIN_PATH="/opt/my_plugins:/opt/more_plugins"
```

3. 安装清单到默认目录：

```cmake
pluginkit_export_plugin_description_file(my_plugins my.plugin.json)
```

4. 运行期新增清单后刷新：

```cpp
loader.refreshDeclaredClasses();
```

## 如何替换日志实现并开启 Debug

1. 实现日志接口：

```cpp
#include <iostream>
#include <memory>
#include <string_view>

#include "pluginkit/logger.hpp"

class MyLogger final : public pluginkit::Logger
{
public:
  void log(pluginkit::LogLevel level, std::string_view message) override
  {
    std::cerr << "[" << pluginkit::logLevelName(level) << "] " << message << '\n';
  }
};
```

2. 启动时注入：

```cpp
pluginkit::setLogger(std::make_shared<MyLogger>());
```

3. 恢复默认实现：

```cpp
pluginkit::setLogger(nullptr);
```

4. 开启 Debug 日志。

Windows PowerShell：

```powershell
$env:PLUGINKIT_DEBUG = "1"
```

Linux / macOS：

```bash
export PLUGINKIT_DEBUG=1
```

## 如何显式加载和卸载插件库

1. 加载：

```cpp
loader.loadLibraryForClass("demo/circle");
```

2. 查询：

```cpp
bool loaded = loader.isClassLoaded("demo/circle");
auto libraries = loader.getRegisteredLibraries();
```

3. 创建并销毁裸指针：

```cpp
auto * raw = loader.createUnmanagedInstance("demo/circle");
delete raw;
```

4. 卸载：

```cpp
int remaining = loader.unloadLibraryForClass("demo/circle");
```

## 如何查看发现的清单和库路径

1. 配置库时打开工具：

```bash
cmake -S . -B build -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build --config Release
cmake --install build --config Release --prefix <prefix>
```

2. 列出插件：

```bash
pluginkit_list_plugins [search_dir...]
```

3. 显示解析结果：

```bash
pluginkit_list_plugins --verbose [search_dir...]
```

4. 查看帮助：

```bash
pluginkit_list_plugins --help
```

## 如何读取插件元数据

1. 创建加载器：

```cpp
pluginkit::ClassLoader<demo::Shape> loader("demo::Shape", {"shape.plugin.json"});
```

2. 查询声明与类型：

```cpp
auto names = loader.getDeclaredClasses();
std::string type = loader.getClassType("demo/circle");
std::string base = loader.getBaseClassType();
```

3. 查询描述、库和清单：

```cpp
std::string description = loader.getClassDescription("demo/circle");
std::string library_path = loader.getClassLibraryPath("demo/circle");
std::string manifest_path = loader.getPluginManifestPath("demo/circle");
```

4. 查询依赖：

```cpp
for (const std::string & dependency : loader.getClassDependencies("demo/circle")) {
  std::printf("dependency: %s\n", dependency.c_str());
}
```

## 如何解析 JSON 文本

1. 包含头文件：

```cpp
#include "pluginkit/json.hpp"
```

2. 解析文本：

```cpp
pluginkit::json::Value root = pluginkit::json::parse(R"({
  "schema_version": 1,
  "library": {"path": "shape_plugins"},
  "plugins": [{"name": "demo/circle", "type": "demo::Circle"}]
})");
```

3. 读取字段：

```cpp
std::int64_t version = root.at("schema_version").as_int64();
std::string path = root.at("library").at("path").as_string();
std::string first_name = root.at("plugins").at(0).at("name").as_string();
```

4. 安全访问可选字段：

```cpp
if (root.at("library").contains("name")) {
  std::string name = root.at("library").at("name").as_string();
}
```

## 如何手动控制插件库符号可见性

1. CMake 中关闭插件库符号导出：

```cmake
find_package(pluginkit 0.1 REQUIRED)

add_library(my_plugins SHARED plugins.cpp)
target_link_libraries(my_plugins PRIVATE pluginkit::pluginkit)
pluginkit_hide_library_symbols(my_plugins)
```

2. 在至少一个源文件中包含注册头：

```cpp
#include "pluginkit/register_macro.hpp"

PLUGINKIT_EXPORT_CLASS(demo::Circle, demo::Shape)
```

3. 安装清单：

```cmake
install(FILES my.plugin.json DESTINATION share/pluginkit)
```
