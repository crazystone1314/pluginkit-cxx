cmake_minimum_required(VERSION 3.20)

project(pluginkit
  VERSION 0.1.0
  DESCRIPTION "通用 C++ 动态插件库：JSON 清单、运行时零依赖"
  LANGUAGES CXX)

# ---- 工程选项 ----
# ---- Project options ----
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PLUGINKIT_TOP_LEVEL ON)
else()
  set(PLUGINKIT_TOP_LEVEL OFF)
endif()

option(PLUGINKIT_BUILD_TESTS "构建测试（依赖 GoogleTest，仅测试期）" ${PLUGINKIT_TOP_LEVEL})
option(PLUGINKIT_BUILD_TOOLS "构建命令行工具" ON)

# ---- 库目标 ----
# ---- Library target ----
# 源文件随里程碑逐步加入（M1: JSON；M2: 日志/动态库/工厂/多库管理；M3: 清单层；M4: 类加载器）
# Sources were added milestone by milestone (M1: JSON; M2: logging/dynamic lib/factory/multi-library; M3: manifest layer; M4: class loader)
set(PLUGINKIT_SOURCES
  src/json.cpp
  src/logger.cpp
  src/shared_library.cpp
  src/meta_object.cpp
  src/multi_library_class_loader.cpp
  src/plugin_manifest.cpp
  src/manifest_locator.cpp
  src/class_loader.cpp
)

add_library(pluginkit SHARED ${PLUGINKIT_SOURCES})
add_library(pluginkit::pluginkit ALIAS pluginkit)

target_compile_features(pluginkit PUBLIC cxx_std_20)

target_compile_definitions(pluginkit PRIVATE PLUGINKIT_BUILDING_DLL)

# POSIX 下 dlopen/dlsym 需要 libdl（Windows/macOS 无需）
# On POSIX, dlopen/dlsym need libdl (not required on Windows/macOS)
# PUBLIC：消费者（宿主可执行文件）也需链 -ldl，旧版 glibc 下必须
# PUBLIC: consumers (host executables) must link -ldl as well, mandatory with older glibc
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
  # /utf-8: both source and execution charsets are UTF-8 (sources contain Chinese strings)
  target_compile_options(pluginkit PRIVATE /W4 /EHsc /utf-8)
else()
  target_compile_options(pluginkit PRIVATE -Wall -Wextra)
endif()

# ---- 安装与打包 ----
# ---- Install and packaging ----
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS pluginkit EXPORT pluginkitTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY include/pluginkit DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# 导出目标与 find_package 配置
# Exported targets and find_package configuration
install(EXPORT pluginkitTargets
  NAMESPACE pluginkit::
  FILE pluginkit-targets.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pluginkit)

configure_package_config_file(cmake/pluginkit-config.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/pluginkit-config.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pluginkit)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/pluginkit-config-version.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/pluginkit-config.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/pluginkit-config-version.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pluginkit)

# 插件工程集成宏（find_package(pluginkit) 后可用）
# Plugin-project integration macros (available after find_package(pluginkit))
install(FILES
  cmake/pluginkit-extras.cmake
  cmake/pluginkit_hide_library_symbols.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pluginkit)

# ---- 命令行工具 ----
# ---- Command-line tools ----
if(PLUGINKIT_BUILD_TOOLS)
  add_subdirectory(tools)
endif()

# ---- 测试 ----
# ---- Tests ----
if(PLUGINKIT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)

  # CLI 冒烟：--help 与扫描测试清单（需工具目标存在）
  # CLI smoke tests: --help and scanning the test manifests (requires the tool target to exist)
  if(PLUGINKIT_BUILD_TOOLS)
    add_test(NAME list_plugins_help COMMAND pluginkit_list_plugins --help)
    add_test(NAME list_plugins_scan
      COMMAND pluginkit_list_plugins ${CMAKE_CURRENT_SOURCE_DIR}/tests/manifests)
  endif()
endif()
