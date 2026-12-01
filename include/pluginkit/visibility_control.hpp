#ifndef PLUGINKIT__VISIBILITY_CONTROL_HPP_
#define PLUGINKIT__VISIBILITY_CONTROL_HPP_

// 符号可见性控制：
// Symbol visibility control:
// - Windows：构建库时定义 PLUGINKIT_BUILDING_DLL，公开符号用 __declspec(dllexport)，
// - Windows: define PLUGINKIT_BUILDING_DLL when building the library; public symbols use __declspec(dllexport),
//   使用方自动获得 __declspec(dllimport)
//   consumers automatically get __declspec(dllimport)
// - GCC/Clang：CMake 默认开启 -fvisibility=hidden，公开符号显式标注 visibility("default")
// - GCC/Clang: CMake enables -fvisibility=hidden by default; public symbols are explicitly annotated visibility("default")
// - 插件库导出的注册表访问函数使用 PLUGINKIT_PLUGIN_EXPORT 显式导出
// - The registry accessor exported by plugin libraries uses PLUGINKIT_PLUGIN_EXPORT for explicit export
//   （插件不受宿主符号隐藏设置影响）
//   (plugins are unaffected by the host's symbol-hiding settings)

#if defined(_WIN32) || defined(__CYGWIN__)

#  ifdef PLUGINKIT_STATIC_DEFINE
#    define PLUGINKIT_PUBLIC
#    define PLUGINKIT_PLUGIN_EXPORT
#  else
#    ifdef PLUGINKIT_BUILDING_DLL
#      define PLUGINKIT_PUBLIC __declspec(dllexport)
#    else
#      define PLUGINKIT_PUBLIC __declspec(dllimport)
#    endif
#    define PLUGINKIT_PLUGIN_EXPORT __declspec(dllexport)
#  endif
#  define PLUGINKIT_LOCAL

#else

#  define PLUGINKIT_PUBLIC __attribute__((visibility("default")))
#  define PLUGINKIT_PLUGIN_EXPORT __attribute__((visibility("default")))
#  define PLUGINKIT_LOCAL __attribute__((visibility("hidden")))

#endif

#endif  // PLUGINKIT__VISIBILITY_CONTROL_HPP_
