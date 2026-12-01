# pluginkit 使用示例
#
# 独立工程：演示 find_package(pluginkit) + 插件库导出 + 宿主应用
#   cmake -S examples -B build -DCMAKE_PREFIX_PATH=<pluginkit 安装前缀>
#   cmake --build build

cmake_minimum_required(VERSION 3.20)
project(pluginkit_examples LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(pluginkit 0.1 REQUIRED)

add_subdirectory(greeter)
add_subdirectory(host)
