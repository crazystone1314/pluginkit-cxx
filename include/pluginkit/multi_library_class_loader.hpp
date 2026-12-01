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
/// Multi-library manager: reference-counted load/unload plus factory collection and lookup
///
/// - Calling loadLibrary multiple times for the same library accumulates the reference count;
///   the library is really unloaded only when the count reaches zero
/// - On load, a snapshot of raw factory pointers is collected through the registry accessor;
///   before unloading, the snapshot is cleared first and then dlclose runs, preventing dangling pointers
/// - In-process plugins: an empty path resolves the registry accessor from the host process's global symbols
///
/// Thread safety: all public interfaces take a lock internally (std::shared_mutex).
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
  /// Load a library by absolute path; an already-loaded library just gets its reference count +1
  /// An empty path loads the in-process plugin registry
  /// Failures throw LibraryLoadException (no half-loaded state is left behind)
  void loadLibrary(const std::string & absolute_path);

  /// 引用计数 -1，归零时卸载；返回剩余计数
  /// 库未加载时抛 LibraryUnloadException
  /// Decrement the reference count and unload at zero; returns the remaining count
  /// Throws LibraryUnloadException when the library is not loaded
  int unloadLibrary(const std::string & absolute_path);

  bool isLibraryLoaded(const std::string & absolute_path) const;

  /// 已加载库路径列表（按字典序；宿主内建以空串表示）
  /// List of loaded library paths (lexicographic; in-process is represented by an empty string)
  std::vector<std::string> getRegisteredLibraries() const;

  /// 查询工厂（仅对已加载库有效）；未找到返回 nullptr
  /// Look up a factory (only valid for loaded libraries); returns nullptr when not found
  impl::AbstractMetaObjectBase * getMetaObject(
    const std::string & base_class,
    const std::string & derived_class) const;

  /// 某库的全部工厂快照（未加载返回空）
  /// Snapshot of all factories of one library (empty when not loaded)
  std::vector<impl::AbstractMetaObjectBase *> getMetaObjectsForLibrary(
    const std::string & absolute_path) const;

private:
  struct LibraryEntry
  {
    std::unique_ptr<SharedLibrary> library;              // 宿主内建插件为空 / null for in-process plugins
    int ref_count = 0;
    std::vector<impl::AbstractMetaObjectBase *> factories;
  };

  using RegistryAccessor = const impl::MetaObjectRegistry & (*)() noexcept;

  /// 解析注册表访问函数；library 为空表示宿主内建
  /// Resolve the registry accessor; a null library means in-process
  static RegistryAccessor resolveRegistryAccessor(
    const std::string & absolute_path, const SharedLibrary * library);

  std::map<std::string, LibraryEntry> libraries_;
  mutable std::shared_mutex mutex_;
};

}  // namespace pluginkit

#endif  // PLUGINKIT__MULTI_LIBRARY_CLASS_LOADER_HPP_
