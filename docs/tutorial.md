# pluginkit 教程

从空目录开始，完成插件库、清单和宿主程序，并运行成功。

以下命令默认在仓库根目录执行。

## 0. 安装工具

Windows PowerShell：

```powershell
winget install Kitware.CMake
winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

安装后关闭并重新打开 PowerShell。

Linux：

```bash
sudo apt update
sudo apt install -y cmake g++
```

macOS：

```bash
brew install cmake
xcode-select --install
```

检查版本：

```bash
cmake --version
```

输出中版本号必须是 `3.20` 或更高。

## 1. 安装 pluginkit

Windows PowerShell：

```powershell
$ROOT = (Get-Location).Path
cmake -S . -B build-tutorial -DCMAKE_BUILD_TYPE=Release -DPLUGINKIT_BUILD_TESTS=OFF -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build-tutorial --config Release
cmake --install build-tutorial --config Release --prefix "$ROOT/install-tutorial"
```

Linux：

```bash
ROOT="$PWD"
cmake -S . -B build-tutorial -DCMAKE_BUILD_TYPE=Release -DPLUGINKIT_BUILD_TESTS=OFF -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build-tutorial
cmake --install build-tutorial --prefix "$ROOT/install-tutorial"
```

macOS：

```bash
ROOT="$PWD"
cmake -S . -B build-tutorial -DCMAKE_BUILD_TYPE=Release -DPLUGINKIT_BUILD_TESTS=OFF -DPLUGINKIT_BUILD_TOOLS=ON
cmake --build build-tutorial
cmake --install build-tutorial --prefix "$ROOT/install-tutorial"
```

Windows 继续在 PowerShell 中执行后续命令；Linux 和 macOS 继续在终端中执行对应命令。

## 2. 新建工程目录

在仓库根目录下新建：

Windows PowerShell：

```powershell
New-Item -ItemType Directory -Force tutorial-demo/include, tutorial-demo/plugins, tutorial-demo/host | Out-Null
```

Linux / macOS：

```bash
mkdir -p tutorial-demo/include tutorial-demo/plugins tutorial-demo/host
```

目录结构：

```text
tutorial-demo/
├── CMakeLists.txt
├── include/
│   └── shape_base.hpp
├── plugins/
│   ├── shape_plugins.cpp
│   └── shape.plugin.json
└── host/
    └── main.cpp
```

## 3. 写入 `include/shape_base.hpp`

```cpp
#ifndef TUTORIAL_DEMO__SHAPE_BASE_HPP_
#define TUTORIAL_DEMO__SHAPE_BASE_HPP_

namespace demo
{

class Shape
{
public:
  virtual ~Shape() = default;
  virtual double area() const = 0;
};

}  // namespace demo

#endif  // TUTORIAL_DEMO__SHAPE_BASE_HPP_
```

## 4. 写入 `plugins/shape_plugins.cpp`

```cpp
#include "shape_base.hpp"

#include "pluginkit/register_macro.hpp"

namespace demo
{

class Circle : public Shape
{
public:
  double area() const override {return 3.14159 * radius_ * radius_;}

private:
  double radius_ = 1.0;
};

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

}  // namespace demo

PLUGINKIT_EXPORT_CLASS(demo::Circle, demo::Shape)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(demo::Rectangle, demo::Shape, (double, double))
```

## 5. 写入 `plugins/shape.plugin.json`

```json
{
  "schema_version": 1,
  "library": {
    "path": "shape_plugins",
    "name": "shape_plugins",
    "version": "1.0.0"
  },
  "plugins": [
    {
      "name": "demo/circle",
      "type": "demo::Circle",
      "base_class_type": "demo::Shape",
      "description": "circle plugin"
    },
    {
      "name": "demo/rectangle",
      "type": "demo::Rectangle",
      "base_class_type": "demo::Shape",
      "description": "rectangle plugin"
    }
  ]
}
```

## 6. 写入 `host/main.cpp`

```cpp
#include <cstdio>
#include <filesystem>
#include <vector>

#include "shape_base.hpp"

#include "pluginkit/class_loader.hpp"
#include "pluginkit/exceptions.hpp"

int main(int argc, char ** argv)
{
  std::vector<std::filesystem::path> manifests;
  if (argc > 1) {
    manifests.emplace_back(argv[1]);
  }

  try {
    pluginkit::ClassLoader<demo::Shape> loader("demo::Shape", manifests);

    auto circle = loader.createSharedInstance("demo/circle");
    auto rectangle = loader.createSharedInstance("demo/rectangle", 2.0, 3.0);

    std::printf("circle area = %.5f\n", circle->area());
    std::printf("rectangle area = %.5f\n", rectangle->area());
    return 0;
  } catch (const pluginkit::PluginkitException & e) {
    std::printf("Error: %s\n", e.what());
    return 1;
  }
}
```

## 7. 写入 `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.20)
project(pluginkit_tutorial LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/utf-8 /EHsc)
endif()

find_package(pluginkit 0.1 REQUIRED)

add_library(shape_plugins SHARED plugins/shape_plugins.cpp)
target_include_directories(shape_plugins PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
pluginkit_export_plugin_description_file(shape_plugins plugins/shape.plugin.json)

install(TARGETS shape_plugins
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)

add_executable(shape_host host/main.cpp)
target_include_directories(shape_host PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(shape_host PRIVATE pluginkit::pluginkit)

install(TARGETS shape_host RUNTIME DESTINATION bin)
```

## 8. 构建并安装教程工程

Windows PowerShell：

```powershell
cd "$ROOT/tutorial-demo"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$ROOT/install-tutorial"
cmake --build build --config Release
cmake --install build --config Release --prefix "$ROOT/tutorial-demo/install"
```

Linux：

```bash
cd "$ROOT/tutorial-demo"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$ROOT/install-tutorial"
cmake --build build
cmake --install build --prefix "$ROOT/tutorial-demo/install"
```

macOS：

```bash
cd "$ROOT/tutorial-demo"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$ROOT/install-tutorial"
cmake --build build
cmake --install build --prefix "$ROOT/tutorial-demo/install"
```

## 9. 运行

后续命令继续使用同一个终端。

Windows PowerShell：

```powershell
$env:PATH = "$ROOT\install-tutorial\bin;$env:PATH"
& "$ROOT\tutorial-demo\install\bin\shape_host.exe" "$ROOT\tutorial-demo\install\share\pluginkit\shape.plugin.json"
```

Linux：

```bash
export LD_LIBRARY_PATH="$ROOT/install-tutorial/lib:$LD_LIBRARY_PATH"
"$ROOT/tutorial-demo/install/bin/shape_host" "$ROOT/tutorial-demo/install/share/pluginkit/shape.plugin.json"
```

macOS：

```bash
export DYLD_LIBRARY_PATH="$ROOT/install-tutorial/lib:$DYLD_LIBRARY_PATH"
"$ROOT/tutorial-demo/install/bin/shape_host" "$ROOT/tutorial-demo/install/share/pluginkit/shape.plugin.json"
```

预期输出：

```text
circle area = 3.14159
rectangle area = 6.00000
```

## 10. 检查安装结果

Windows PowerShell：

```powershell
Get-ChildItem "$ROOT/install-tutorial/bin"
Get-ChildItem "$ROOT/tutorial-demo/install/bin"
Get-ChildItem "$ROOT/tutorial-demo/install/share/pluginkit"
```

Linux / macOS：

```bash
ls "$ROOT/install-tutorial/lib"
ls "$ROOT/tutorial-demo/install/bin"
ls "$ROOT/tutorial-demo/install/share/pluginkit"
```

应看到：

```text
pluginkit.dll
shape_host.exe
shape_plugins.dll
shape.plugin.json
```

Linux 对应 `libpluginkit.so`、`libshape_plugins.so`；macOS 对应 `libpluginkit.dylib`、`libshape_plugins.dylib`。

## 11. 使用命令行工具

Windows PowerShell：

```powershell
& "$ROOT/install-tutorial/bin/pluginkit_list_plugins.exe" "$ROOT/tutorial-demo/install/share/pluginkit"
```

Linux / macOS：

```bash
"$ROOT/install-tutorial/bin/pluginkit_list_plugins" "$ROOT/tutorial-demo/install/share/pluginkit"
```
