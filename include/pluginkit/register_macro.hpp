#ifndef PLUGINKIT__REGISTER_MACRO_HPP_
#define PLUGINKIT__REGISTER_MACRO_HPP_

#include "pluginkit/meta_object.hpp"
#include "pluginkit/meta_object_registry.hpp"
#include "pluginkit/visibility_control.hpp"

// ============================================================================
// 插件注册宏
// Plugin registration macros
//
// 用法（插件库源码中，全局作用域）：
// Usage (inside plugin library sources, at global scope):
//
//   PLUGINKIT_EXPORT_CLASS(my_ns::Foo, base_ns::Base)
//   PLUGINKIT_EXPORT_CLASS_WITH_ARGS(my_ns::Bar, base_ns::Base, (std::string, int))
//   PLUGINKIT_EXPORT_CLASS_MULTI_BASE(my_ns::Widget, (base_ns::Base, other_ns::Iface))
//
// 每个宏实例化一个静态 MetaObject 工厂，库加载时自注册进本库注册表。
// Each macro instantiates a static MetaObject factory that self-registers into the local
// registry when the library is loaded.
// 注册表访问函数 pluginkit_get_meta_object_registry 由本头文件自动提供。
// The registry accessor pluginkit_get_meta_object_registry is provided automatically by this header.
// ============================================================================

// ---- 预处理工具 ----
// ---- Preprocessor utilities ----
#define PLUGINKIT_PP_CAT(a, b) PLUGINKIT_PP_CAT_(a, b)
#define PLUGINKIT_PP_CAT_(a, b) a##b

/// 解包括号：(a, b) -> a, b
/// Strip parentheses: (a, b) -> a, b
#define PLUGINKIT_DETAIL_UNPAREN(...) __VA_ARGS__

/// 变参计数（支持 1~8 个参数）
/// Variadic argument count (supports 1 to 8 arguments)
#define PLUGINKIT_DETAIL_NARG(...) \
  PLUGINKIT_DETAIL_NARG_(__VA_ARGS__, 8, 7, 6, 5, 4, 3, 2, 1)
#define PLUGINKIT_DETAIL_NARG_(_1, _2, _3, _4, _5, _6, _7, _8, N, ...) N

// ---- 单个工厂注册 ----
// ---- Single factory registration ----
#define PLUGINKIT_DETAIL_REGISTER_ONE(Derived, Base) \
  [[maybe_unused]] static ::pluginkit::impl::MetaObject<Derived, Base> \
    PLUGINKIT_PP_CAT(pluginkit_meta_object_, __COUNTER__){}

#define PLUGINKIT_DETAIL_REGISTER_ARGS(Derived, Base, ...) \
  [[maybe_unused]] static ::pluginkit::impl::MetaObject<Derived, Base, __VA_ARGS__> \
    PLUGINKIT_PP_CAT(pluginkit_meta_object_, __COUNTER__){}

// ---- 多基类注册（1~8 个基类）----
// ---- Multi-base registration (1 to 8 base classes) ----
#define PLUGINKIT_DETAIL_MULTI_1(Derived, B1) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B1);
#define PLUGINKIT_DETAIL_MULTI_2(Derived, B1, B2) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B1); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B2);
#define PLUGINKIT_DETAIL_MULTI_3(Derived, B1, B2, B3) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B1); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B2); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B3);
#define PLUGINKIT_DETAIL_MULTI_4(Derived, B1, B2, B3, B4) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B1); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B2); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B3); \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B4);
#define PLUGINKIT_DETAIL_MULTI_5(Derived, B1, B2, B3, B4, B5) \
  PLUGINKIT_DETAIL_MULTI_4(Derived, B1, B2, B3, B4) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B5);
#define PLUGINKIT_DETAIL_MULTI_6(Derived, B1, B2, B3, B4, B5, B6) \
  PLUGINKIT_DETAIL_MULTI_5(Derived, B1, B2, B3, B4, B5) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B6);
#define PLUGINKIT_DETAIL_MULTI_7(Derived, B1, B2, B3, B4, B5, B6, B7) \
  PLUGINKIT_DETAIL_MULTI_6(Derived, B1, B2, B3, B4, B5, B6) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B7);
#define PLUGINKIT_DETAIL_MULTI_8(Derived, B1, B2, B3, B4, B5, B6, B7, B8) \
  PLUGINKIT_DETAIL_MULTI_7(Derived, B1, B2, B3, B4, B5, B6, B7) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, B8);

#define PLUGINKIT_DETAIL_MULTI_DISPATCH(N, Derived, ...) \
  PLUGINKIT_PP_CAT(PLUGINKIT_DETAIL_MULTI_, N)(Derived, __VA_ARGS__)

// ============================================================================
// 公开宏
// Public macros
// ============================================================================

/// 注册默认构造的插件类：Derived 注册到 Base 接口
/// Register a default-constructible plugin class: Derived registered against the Base interface
#define PLUGINKIT_EXPORT_CLASS(Derived, Base) \
  PLUGINKIT_DETAIL_REGISTER_ONE(Derived, Base);

/// 注册带构造参数的插件类：ArgsTuple 形如 (std::string, int)
/// Register a plugin class with constructor arguments: ArgsTuple looks like (std::string, int)
#define PLUGINKIT_EXPORT_CLASS_WITH_ARGS(Derived, Base, ArgsTuple) \
  PLUGINKIT_DETAIL_REGISTER_ARGS(Derived, Base, PLUGINKIT_DETAIL_UNPAREN ArgsTuple);

/// 注册一个派生类到多个基类接口：Bases 形如 (Base1, Base2, ...)
/// Register one derived class against multiple base interfaces: Bases looks like (Base1, Base2, ...)
#define PLUGINKIT_EXPORT_CLASS_MULTI_BASE(Derived, Bases) \
  PLUGINKIT_DETAIL_MULTI_DISPATCH( \
    PLUGINKIT_DETAIL_NARG(PLUGINKIT_DETAIL_UNPAREN Bases), Derived, \
    PLUGINKIT_DETAIL_UNPAREN Bases);

// ============================================================================
// 每库注册表访问函数（固定 C 符号）
// Per-library registry accessor (a fixed C symbol)
//
// 任何包含本头文件的翻译单元都会发射该函数；同一 DSO 内的多份定义
// 通过 inline（MSVC COMDAT 折叠）/ weak（GCC/Clang）合并，不会冲突。
// Every translation unit that includes this header emits the function; multiple definitions
// inside one DSO are merged via inline (MSVC COMDAT folding) / weak (GCC/Clang) and never clash.
// 函数体精确引用了本 DSO 的隐藏可见性注册表 getLocalRegistry()，
// 保证每个插件库持有独立注册表实例。
// The body references exactly this DSO's hidden-visibility registry getLocalRegistry(),
// guaranteeing that every plugin library holds an independent registry instance.
//
// 宿主内建插件场景（清单 library.path 为空串）：宿主可执行文件需导出
// In-process plugin scenario (manifest library.path is an empty string): the host executable must export
// 该符号——POSIX 需链接 -rdynamic（CMake：ENABLE_EXPORTS ON）；
// this symbol — on POSIX link with -rdynamic (CMake: ENABLE_EXPORTS ON);
// Windows dllexport 会写入可执行文件导出表，无需额外选项。
// on Windows dllexport writes it into the executable's export table, no extra option needed.
// ============================================================================
extern "C" inline PLUGINKIT_PLUGIN_EXPORT const ::pluginkit::impl::MetaObjectRegistry &
pluginkit_get_meta_object_registry() noexcept
{
  return ::pluginkit::impl::getLocalRegistry();
}

#if defined(_MSC_VER)
// MSVC：静态锚点使 inline 函数在编译期发射；dllexport 保证链接期保留导出
// MSVC: the static anchor forces compile-time emission of the inline function; dllexport keeps the export at link time
#  define PLUGINKIT_DETAIL_ANCHOR_USED
#else
// GCC/Clang：used 属性防止锚点被优化删除，保证 inline 函数发射
// GCC/Clang: the used attribute prevents the anchor from being optimized away, guaranteeing function emission
#  define PLUGINKIT_DETAIL_ANCHOR_USED __attribute__((used))
#endif

namespace pluginkit
{
namespace impl
{
namespace detail
{
/// 强制每个包含本头的 TU 发射访问函数（inline 函数未被 odr 使用时不会发射）
/// Force every TU including this header to emit the accessor (inline functions are not emitted unless odr-used)
PLUGINKIT_DETAIL_ANCHOR_USED
static const void * const pluginkit_registry_accessor_anchor =
  reinterpret_cast<const void *>(&pluginkit_get_meta_object_registry);
}  // namespace detail
}  // namespace impl
}  // namespace pluginkit

#endif  // PLUGINKIT__REGISTER_MACRO_HPP_
