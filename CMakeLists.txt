cmake_minimum_required(VERSION 3.20)

project(pluginkit
  VERSION 0.1.0
  DESCRIPTION "通用 C++ 动态插件库：JSON 清单、运行时零依赖"
  LANGUAGES CXX)

# ---- 工程选项 ----
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PLUGINKIT_TOP_LEVEL ON)
else()
  set(PLUGINKIT_TOP_LEVEL OFF)
endif()

option(PLUGINKIT_BUILD_TESTS "构建测试（依赖 GoogleTest，仅测试期）" ${PLUGINKIT_TOP_LEVEL})
option(PLUGINKIT_BUILD_TOOLS "构建命令行工具" ON)

# ---- 库目标 ----
# 源文件随里程碑逐步加入（M1: JSON；M2: 日志/动态库/工厂/多库管理）
set(PLUGINKIT_SOURCES
  src/json.cpp
  src/logger.cpp
  src/shared_library.cpp
  src/meta_object.cpp
  src/multi_library_class_loader.cpp
)

add_library(pluginkit SHARED ${PLUGINKIT_SOURCES})
add_library(pluginkit::pluginkit ALIAS pluginkit)

target_compile_features(pluginkit PUBLIC cxx_std_20)

target_compile_definitions(pluginkit PRIVATE PLUGINKIT_BUILDING_DLL)

# POSIX 下 dlopen/dlsym 需要 libdl（Windows/macOS 无需）
# PUBLIC：消费者（宿主可执行文件）也需链 -ldl，旧版 glibc 下必须
if(CMAKE_DL_LIBS)
  target_link_libraries(pluginkit PUBLIC ${CMAKE_DL_LIBS})
endif()

target_include_directories(pluginkit PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)

set_target_properties(pluginkit PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  WINDOWS_EXPORT_ALL_SYMBOLS OFF)

if(MSVC)
  # /utf-8：源码与执行字符集均为 UTF-8（源文件含中文字符串）
  target_compile_options(pluginkit PRIVATE /W4 /EHsc /utf-8)
else()
  target_compile_options(pluginkit PRIVATE -Wall -Wextra)
endif()

# ---- 安装（完整打包 M5 补全）----
include(GNUInstallDirs)
install(TARGETS pluginkit
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/pluginkit DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# ---- 测试 ----
if(PLUGINKIT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()

# ---- 命令行工具（M5 引入）----
if(PLUGINKIT_BUILD_TOOLS AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools/CMakeLists.txt)
  add_subdirectory(tools)
endif()
