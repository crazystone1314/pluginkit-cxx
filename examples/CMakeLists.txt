# pluginkit 使用示例
# pluginkit usage examples
#
# 独立工程：演示 find_package(pluginkit) + 插件库导出 + 宿主应用
# Standalone project: demonstrates find_package(pluginkit) + plugin library export + host application
#   cmake -S examples -B build -DCMAKE_PREFIX_PATH=<pluginkit 安装前缀>
#   cmake -S examples -B build -DCMAKE_PREFIX_PATH=<pluginkit install prefix>
#   cmake --build build

cmake_minimum_required(VERSION 3.20)
project(pluginkit_examples LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 源码含中文注释/字符串：MSVC 需显式指定 UTF-8
# Sources contain Chinese comments/strings: MSVC needs an explicit UTF-8 flag
if(MSVC)
  add_compile_options(/utf-8 /EHsc)
endif()

find_package(pluginkit 0.1 REQUIRED)

add_subdirectory(greeter)
add_subdirectory(host)
