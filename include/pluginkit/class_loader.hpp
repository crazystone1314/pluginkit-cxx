#ifndef PLUGINKIT__CLASS_LOADER_HPP_
#define PLUGINKIT__CLASS_LOADER_HPP_

#include <filesystem>
#include <map>
#include <memory>
#include <shared_mutex>
#include <string>
#include <utility>
#include <vector>

#include "pluginkit/manifest_locator.hpp"
#include "pluginkit/multi_library_class_loader.hpp"
#include "pluginkit/plugin_desc.hpp"
#include "pluginkit/plugin_manifest.hpp"
#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

namespace detail
{

/// 共享/独占指针销毁器：销毁插件实例并释放库引用计数
/// Shared/unique pointer deleter: destroys the plugin instance and releases the library reference count
class PluginDeleter;

/// 解析库路径：空串原样返回（宿主内建）；绝对路径原样；
/// 相对名按清单目录与平台命名变体解析为绝对路径；
/// 全部失败抛 LibraryLoadException（附已尝试路径列表）
/// Resolve a library path: an empty string is returned as-is (in-process); absolute paths pass through;
/// relative names are resolved against the manifest directory and platform naming variants
/// into absolute paths; total failure throws LibraryLoadException (with the attempted paths)
PLUGINKIT_PUBLIC std::string resolveLibraryPath(
  const std::string & declared_path, const std::string & manifest_path);

}  // namespace detail

/// 类型安全的插件类加载器
///
/// - 构造时扫描清单（显式路径/环境变量/默认目录，见 ManifestLocator），
///   过滤出 base_class 匹配的插件
/// - create* 隐式加载对应库（引用计数 +1）；shared/unique 指针的
///   deleter 在销毁时自动减少计数
/// - 构造参数不做编译期校验（基类为抽象类，无法用 is_constructible 判定），
///   由注册侧 static_assert + 运行时 typeid/参数签名双校验保证安全
///
/// 线程安全：查询接口持共享锁，创建/加载/刷新持独占锁。
/// Type-safe plugin class loader
///
/// - Construction scans manifests (explicit paths / environment variable / default directories,
///   see ManifestLocator) and filters plugins whose base_class matches
/// - create* implicitly loads the owning library (reference count +1); shared/unique pointer
///   deleters automatically decrement the count on destruction
/// - Constructor arguments are not checked at compile time (the base class is usually abstract,
///   so is_constructible cannot decide it); safety comes from a registering-side static_assert
///   plus runtime dual checks of typeid name and argument signature
///
/// Thread safety: query interfaces take a shared lock; creation/load/refresh take an exclusive lock.
template<class T>
class ClassLoader
{
public:
  using SharedPtr = std::shared_ptr<T>;
  using UniquePtr = std::unique_ptr<T, detail::PluginDeleter>;

  struct Options
  {
    /// 额外搜索目录（优先级仅次于显式清单路径）
    /// Extra search directories (priority just below explicit manifest paths)
    std::vector<std::filesystem::path> search_paths{};
  };

  /// 构造即扫描清单；清单解析失败抛 ManifestFormatException/JsonParseException
  /// Manifest scanning happens in the constructor; parse failures throw ManifestFormatException/JsonParseException
  explicit ClassLoader(
    std::string base_class,
    std::vector<std::filesystem::path> manifest_paths = {},
    Options options = {});

  ~ClassLoader() = default;

  ClassLoader(const ClassLoader &) = delete;
  ClassLoader & operator=(const ClassLoader &) = delete;
  ClassLoader(ClassLoader &&) = delete;
  ClassLoader & operator=(ClassLoader &&) = delete;

  // ---- 实例创建（隐式 loadLibraryForClass）----
  // ---- Instance creation (implicit loadLibraryForClass) ----
  // 参数不匹配时抛 CreateClassException（构造参数签名运行时校验）
  // Argument mismatches throw CreateClassException (constructor-argument signature checked at runtime)

  /// 创建共享实例；销毁时自动减引用计数
  /// Create a shared instance; the reference count is decremented automatically on destruction
  template<typename... Args>
  SharedPtr createSharedInstance(const std::string & lookup_name, Args && ... args);

  /// 创建独占实例；销毁时自动减引用计数
  /// Create a unique instance; the reference count is decremented automatically on destruction
  template<typename... Args>
  UniquePtr createUniqueInstance(const std::string & lookup_name, Args && ... args);

  /// 创建裸指针实例；调用方负责 delete 并保证在 unloadLibraryForClass 之前完成
  /// Create a raw-pointer instance; the caller must delete it and guarantee that happens before unloadLibraryForClass
  template<typename... Args>
  T * createUnmanagedInstance(const std::string & lookup_name, Args && ... args);

  // ---- 查询 ----
  // ---- Queries ----

  /// 全部已声明查找名（按字典序）
  /// All declared lookup names (lexicographic order)
  std::vector<std::string> getDeclaredClasses() const;

  /// 类描述（可能为空串）
  /// Class description (may be empty)
  std::string getClassDescription(const std::string & lookup_name) const;

  /// 派生类全限定名
  /// Fully-qualified derived class name
  std::string getClassType(const std::string & lookup_name) const;

  /// 本加载器管理的基类全限定名
  /// Fully-qualified base class name managed by this loader
  std::string getBaseClassType() const;

  /// 类所属库的解析路径（无法解析时返回清单原始声明值；宿主内建返回空串）
  /// Resolved path of the owning library (falls back to the raw manifest value when unresolvable;
  /// empty string for in-process plugins)
  std::string getClassLibraryPath(const std::string & lookup_name) const;

  /// 类所属清单文件路径
  /// Manifest file path declaring the class
  std::string getPluginManifestPath(const std::string & lookup_name) const;

  /// 类声明的依赖（仅元数据）
  /// Dependencies declared by the class (metadata only)
  std::vector<std::string> getClassDependencies(const std::string & lookup_name) const;

  /// 查找名是否已声明（不尝试加载）
  /// Whether the lookup name is declared (never attempts to load)
  bool isClassAvailable(const std::string & lookup_name) const;

  /// 类所属库是否已加载
  /// Whether the library owning the class is loaded
  bool isClassLoaded(const std::string & lookup_name) const;

  /// 已加载库路径列表（宿主内建以空串表示）
  /// List of loaded library paths (in-process is represented by an empty string)
  std::vector<std::string> getRegisteredLibraries() const;

  // ---- 库生命周期 ----
  // ---- Library lifecycle ----

  /// 加载类所属库，引用计数 +1（幂等）
  /// Load the library owning the class, reference count +1 (idempotent)
  void loadLibraryForClass(const std::string & lookup_name);

  /// 类所属库引用计数 -1，归零时卸载；返回剩余计数
  /// Decrement the owning library's reference count, unload at zero; returns the remaining count
  int unloadLibraryForClass(const std::string & lookup_name);

  /// 重新扫描清单并重建声明列表（不影响已加载库）
  /// Re-scan manifests and rebuild the declared list (does not affect loaded libraries)
  void refreshDeclaredClasses();

private:
  /// 查找描述；不存在抛 PluginNotFoundException
  /// Find the descriptor; throws PluginNotFoundException when missing
  const PluginDesc & findDescLocked(const std::string & lookup_name) const;

  /// 解析（并缓存）库路径（缓存可变更，逻辑常量）
  /// Resolve (and cache) the library path (the cache is mutable; logically const)
  const std::string & ensureResolvedLocked(const PluginDesc & desc) const;

  /// 确保库已加载（+1），创建实例并返回；失败回滚引用计数并抛出
  /// Ensure the library is loaded (+1), create the instance and return it; roll back the count on failure
  template<typename... Args>
  T * createRawLocked(const PluginDesc & desc, Args && ... args);

  /// 重新发现清单并重建 classes_available_
  /// Rediscover manifests and rebuild classes_available_
  void rediscoverLocked();

  std::string base_class_;
  std::vector<std::filesystem::path> manifest_paths_;
  Options options_;
  std::shared_ptr<MultiLibraryClassLoader> loader_;
  std::map<std::string, PluginDesc> classes_available_;          // 查找名 → 描述（有序）/ lookup name -> descriptor (ordered)
  mutable std::map<std::string, std::string> resolved_paths_;    // 声明路径 → 解析路径 / declared path -> resolved path
  mutable std::shared_mutex mutex_;
};

}  // namespace pluginkit

// 模板实现分离
// Template implementation separated into its own file
#include "pluginkit/class_loader_imp.hpp"

#endif  // PLUGINKIT__CLASS_LOADER_HPP_
