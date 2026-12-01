#ifndef PLUGINKIT__MULTI_LIBRARY_CLASS_LOADER_HPP_
#define PLUGINKIT__MULTI_LIBRARY_CLASS_LOADER_HPP_

#include <map>
#include <memory>
#include <shared_mutex>
#include <string>
#include <vector>

#include "pluginkit/meta_object.hpp"
#include "pluginkit/meta_object_registry.hpp"
#include "pluginkit/shared_library.hpp"
#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 多库管理器：引用计数式加载/卸载、工厂收集与查询
///
/// - 同一库被多次 loadLibrary：引用计数累加，归零才真正卸载
/// - 加载时通过注册表访问函数收集工厂裸指针快照；
///   卸载前先清空快照再 dlclose，防止悬垂
/// - 宿主内建插件：路径为空串时从宿主进程全局符号中解析注册表访问函数
///
/// 线程安全：所有公开接口内部加锁（std::shared_mutex）。
class PLUGINKIT_PUBLIC MultiLibraryClassLoader
{
public:
  MultiLibraryClassLoader();
  ~MultiLibraryClassLoader();

  MultiLibraryClassLoader(const MultiLibraryClassLoader &) = delete;
  MultiLibraryClassLoader & operator=(const MultiLibraryClassLoader &) = delete;

  /// 加载库（绝对路径）；已加载则引用计数 +1
  /// 路径为空串表示加载宿主内建插件注册表
  /// 失败抛 LibraryLoadException（不残留半加载状态）
  void loadLibrary(const std::string & absolute_path);

  /// 引用计数 -1，归零时卸载；返回剩余计数
  /// 库未加载时抛 LibraryUnloadException
  int unloadLibrary(const std::string & absolute_path);

  bool isLibraryLoaded(const std::string & absolute_path) const;

  /// 已加载库路径列表（按字典序；宿主内建以空串表示）
  std::vector<std::string> getRegisteredLibraries() const;

  /// 查询工厂（仅对已加载库有效）；未找到返回 nullptr
  impl::AbstractMetaObjectBase * getMetaObject(
    const std::string & base_class,
    const std::string & derived_class) const;

  /// 某库的全部工厂快照（未加载返回空）
  std::vector<impl::AbstractMetaObjectBase *> getMetaObjectsForLibrary(
    const std::string & absolute_path) const;

private:
  struct LibraryEntry
  {
    std::unique_ptr<SharedLibrary> library;              // 宿主内建插件为空
    int ref_count = 0;
    std::vector<impl::AbstractMetaObjectBase *> factories;
  };

  using RegistryAccessor = const impl::MetaObjectRegistry & (*)() noexcept;

  /// 解析注册表访问函数；library 为空表示宿主内建
  static RegistryAccessor resolveRegistryAccessor(
    const std::string & absolute_path, const SharedLibrary * library);

  std::map<std::string, LibraryEntry> libraries_;
  mutable std::shared_mutex mutex_;
};

}  // namespace pluginkit

#endif  // PLUGINKIT__MULTI_LIBRARY_CLASS_LOADER_HPP_
