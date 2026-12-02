#ifndef PLUGINKIT__META_OBJECT_REGISTRY_HPP_
#define PLUGINKIT__META_OBJECT_REGISTRY_HPP_

#include <cstddef>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <utility>
#include <vector>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{
namespace impl
{

class AbstractMetaObjectBase;  // 前向声明（注册表仅持有裸指针）/ forward declaration (the registry only holds raw pointers)

/// 注册表访问函数符号名（固定 C 符号）：
/// 插件库或宿主内建注册方须导出
///   extern "C" PLUGINKIT_PLUGIN_EXPORT
///   const pluginkit::impl::MetaObjectRegistry & pluginkit_get_meta_object_registry() noexcept;
/// Registry accessor symbol name (a fixed C symbol):
/// plugin libraries or the in-process host must export
///   extern "C" PLUGINKIT_PLUGIN_EXPORT
///   const pluginkit::impl::MetaObjectRegistry & pluginkit_get_meta_object_registry() noexcept;
inline constexpr char kRegistryAccessorSymbol[] = "pluginkit_get_meta_object_registry";

/// 每库工厂注册表：键为 (base_class, derived_class)
///
/// 工厂对象是插件库内静态对象，注册表只存裸指针；
/// 方法全部内联以便各 DSO 独立实例化（不跨库共享实现）。
/// Per-library factory registry keyed by (base_class, derived_class)
///
/// Factory objects are static objects inside the plugin library and the registry stores
/// only raw pointers; all methods are inline so each DSO instantiates its own copy
/// (implementations are never shared across libraries).
class MetaObjectRegistry
{
public:
  void add(
    const std::string & base_class,
    const std::string & derived_class,
    AbstractMetaObjectBase * factory)
  {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    factories_[{base_class, derived_class}] = factory;
  }

  AbstractMetaObjectBase * find(
    const std::string & base_class,
    const std::string & derived_class) const
  {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    const auto it = factories_.find({base_class, derived_class});
    return it == factories_.end() ? nullptr : it->second;
  }

  /// 全部工厂快照（库加载时由 MultiLibraryClassLoader 收集）
  /// Snapshot of all factories (collected by MultiLibraryClassLoader when the library loads)
  std::vector<AbstractMetaObjectBase *> all() const
  {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    std::vector<AbstractMetaObjectBase *> result;
    result.reserve(factories_.size());
    for (const auto & [key, factory] : factories_) {
      result.push_back(factory);
    }
    return result;
  }

  std::size_t size() const
  {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return factories_.size();
  }

private:
  std::map<std::pair<std::string, std::string>, AbstractMetaObjectBase *> factories_;
  mutable std::shared_mutex mutex_;
};

/// 本 DSO 的静态注册表
///
/// 隐藏可见性的内联函数：GCC/Clang 下每个 DSO 持有独立实例
/// （依赖 -fvisibility=hidden）；Windows 下各 DLL 天然隔离。
/// 函数内静态在首个工厂构造时惰性初始化，避免静态初始化顺序问题。
/// Static registry of the current DSO
///
/// A hidden-visibility inline function: under GCC/Clang each DSO holds its own instance
/// (relies on -fvisibility=hidden); on Windows each DLL is naturally isolated.
/// The function-local static is lazily initialized when the first factory is constructed,
/// avoiding static initialization order problems.
inline PLUGINKIT_LOCAL MetaObjectRegistry & getLocalRegistry()
{
  static MetaObjectRegistry registry;
  return registry;
}

}  // namespace impl
}  // namespace pluginkit

#endif  // PLUGINKIT__META_OBJECT_REGISTRY_HPP_
