#ifndef PLUGINKIT__CLASS_LOADER_IMP_HPP_
#define PLUGINKIT__CLASS_LOADER_IMP_HPP_

#include <exception>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/logger.hpp"
#include "pluginkit/meta_object.hpp"

namespace pluginkit
{

namespace detail
{

/// 共享/独占指针销毁器：销毁插件实例并释放库引用计数
/// Shared/unique pointer deleter: destroys the plugin instance and releases the library reference count
class PluginDeleter
{
public:
  PluginDeleter() = default;
  PluginDeleter(std::shared_ptr<MultiLibraryClassLoader> loader, std::string library_path)
  : loader_(std::move(loader)), library_path_(std::move(library_path)) {}

  template<class U>
  void operator()(U * instance) const noexcept
  {
    delete instance;
    if (loader_) {
      try {
        loader_->unloadLibrary(library_path_);
      } catch (...) {
        // 销毁阶段不抛出
        // Never throw during destruction
      }
    }
  }

private:
  std::shared_ptr<MultiLibraryClassLoader> loader_;
  std::string library_path_;
};

namespace impl_detail
{

/// 零参防空：makeCtorArgsSignature<>() 无法匹配非模板重载
/// Guard against zero arguments: makeCtorArgsSignature<>() cannot select the non-template overload
template<class ... Args>
std::string ctorSignatureOf()
{
  if constexpr (sizeof...(Args) > 0) {
    return pluginkit::impl::makeCtorArgsSignature<Args...>();
  } else {
    return {};
  }
}

}  // namespace impl_detail
}  // namespace detail

// ============================================================================
// 构造 / 刷新
// Construction / refresh
// ============================================================================

template<class T>
ClassLoader<T>::ClassLoader(
  std::string base_class,
  std::vector<std::filesystem::path> manifest_paths,
  Options options)
: base_class_(std::move(base_class)),
  manifest_paths_(std::move(manifest_paths)),
  options_(std::move(options)),
  loader_(std::make_shared<MultiLibraryClassLoader>())
{
  rediscoverLocked();
}

template<class T>
void ClassLoader<T>::refreshDeclaredClasses()
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  rediscoverLocked();
}

template<class T>
void ClassLoader<T>::rediscoverLocked()
{
  classes_available_.clear();
  resolved_paths_.clear();

  const std::vector<std::filesystem::path> manifests =
    ManifestLocator::findManifests(manifest_paths_, options_.search_paths);
  for (const std::filesystem::path & manifest_path : manifests) {
    // 解析失败直接上抛（ManifestFormatException / JsonParseException）
    // Parse failures propagate directly (ManifestFormatException / JsonParseException)
    const PluginManifest manifest = PluginManifest::fromFile(manifest_path);
    for (const PluginDesc & desc : manifest.plugins()) {
      if (desc.base_class != base_class_) {
        continue;
      }
      const auto existing = classes_available_.find(desc.lookup_name);
      if (existing != classes_available_.end()) {
        detail::log(
          LogLevel::Warn,
          "Duplicate lookup name, later definition overrides earlier: " + desc.lookup_name +
          " (" + existing->second.manifest_path + " -> " + desc.manifest_path + ")");
      }
      classes_available_[desc.lookup_name] = desc;
    }
  }
}

// ============================================================================
// 内部辅助
// Internal helpers
// ============================================================================

template<class T>
const PluginDesc & ClassLoader<T>::findDescLocked(const std::string & lookup_name) const
{
  const auto it = classes_available_.find(lookup_name);
  if (it == classes_available_.end()) {
    throw PluginNotFoundException(
      "Plugin not declared in any manifest: \"" + lookup_name + "\" (base class " + base_class_ +
      "; see getDeclaredClasses() for available lookup names)");
  }
  return it->second;
}

template<class T>
const std::string & ClassLoader<T>::ensureResolvedLocked(const PluginDesc & desc) const
{
  const auto it = resolved_paths_.find(desc.library_path);
  if (it != resolved_paths_.end()) {
    return it->second;
  }
  std::string resolved = detail::resolveLibraryPath(desc.library_path, desc.manifest_path);
  return resolved_paths_.emplace(desc.library_path, std::move(resolved)).first->second;
}

template<class T>
template<typename... Args>
T * ClassLoader<T>::createRawLocked(const PluginDesc & desc, Args && ... args)
{
  const std::string & library_path = ensureResolvedLocked(desc);
  loader_->loadLibrary(library_path);  // 引用计数 +1 / reference count +1

  try {
    pluginkit::impl::AbstractMetaObjectBase * factory =
      loader_->getMetaObject(base_class_, desc.derived_class);
    if (factory == nullptr) {
      throw CreateClassException(
        "No factory in registry (base=" + base_class_ + ", derived=" + desc.derived_class +
        "): check that the library is loaded and the registration macro's base class "
        "matches the manifest");
    }
    // 基类一致性：跨 DSO 安全的名字符串比对（不比较 type_info 指针）
    // Base-class consistency: cross-DSO-safe name-string comparison (never compares type_info pointers)
    if (factory->typeidBaseClassName() != typeid(T).name()) {
      throw CreateClassException(
        "Base class mismatch: host typeid(T).name()=\"" + std::string(typeid(T).name()) +
        "\", factory-declared typeid name=\"" + factory->typeidBaseClassName() +
        "\" (derived class " + desc.derived_class + ")");
    }
    // 构造参数签名校验
    // Constructor-argument signature check
    const std::string expected = detail::impl_detail::ctorSignatureOf<Args...>();
    if (factory->ctorArgsSignature() != expected) {
      throw CreateClassException(
        "Constructor argument signature mismatch: called \"" + expected + "\", factory " +
        "declares \"" + factory->ctorArgsSignature() + "\" (derived class " + desc.derived_class +
        ")");
    }

    std::tuple<std::decay_t<Args>...> args_tuple(std::forward<Args>(args)...);
    void * raw = nullptr;
    try {
      raw = factory->createRaw(&args_tuple);
    } catch (const CreateClassException &) {
      throw;
    } catch (const std::exception & e) {
      throw CreateClassException(
        "Plugin constructor threw an exception (derived class " + desc.derived_class + "): " +
        e.what());
    } catch (...) {
      throw CreateClassException(
        "Plugin constructor threw an unknown exception (derived class " + desc.derived_class +
        ")");
    }
    if (raw == nullptr) {
      throw CreateClassException(
        "Plugin factory returned a null pointer (derived class " + desc.derived_class + ")");
    }
    return static_cast<T *>(raw);
  } catch (...) {
    // 创建失败：回滚本函数内的 +1
    // Creation failed: roll back the +1 taken inside this function
    try {
      loader_->unloadLibrary(library_path);
    } catch (...) {
    }
    throw;
  }
}

// ============================================================================
// 实例创建
// Instance creation
// ============================================================================

template<class T>
template<typename... Args>
typename ClassLoader<T>::SharedPtr ClassLoader<T>::createSharedInstance(
  const std::string & lookup_name, Args && ... args)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  T * instance = createRawLocked(desc, std::forward<Args>(args)...);
  const std::string library_path = ensureResolvedLocked(desc);
  try {
    return SharedPtr(instance, detail::PluginDeleter(loader_, library_path));
  } catch (...) {
    delete instance;
    try {
      loader_->unloadLibrary(library_path);
    } catch (...) {
    }
    throw;
  }
}

template<class T>
template<typename... Args>
typename ClassLoader<T>::UniquePtr ClassLoader<T>::createUniqueInstance(
  const std::string & lookup_name, Args && ... args)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  T * instance = createRawLocked(desc, std::forward<Args>(args)...);
  const std::string library_path = ensureResolvedLocked(desc);
  try {
    return UniquePtr(instance, detail::PluginDeleter(loader_, library_path));
  } catch (...) {
    delete instance;
    try {
      loader_->unloadLibrary(library_path);
    } catch (...) {
    }
    throw;
  }
}

template<class T>
template<typename... Args>
T * ClassLoader<T>::createUnmanagedInstance(const std::string & lookup_name, Args && ... args)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  return createRawLocked(desc, std::forward<Args>(args)...);
}

// ============================================================================
// 查询
// Queries
// ============================================================================

template<class T>
std::vector<std::string> ClassLoader<T>::getDeclaredClasses() const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  std::vector<std::string> names;
  names.reserve(classes_available_.size());
  for (const auto & [lookup_name, desc] : classes_available_) {
    names.push_back(lookup_name);
  }
  return names;
}

template<class T>
std::string ClassLoader<T>::getClassDescription(const std::string & lookup_name) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return findDescLocked(lookup_name).description;
}

template<class T>
std::string ClassLoader<T>::getClassType(const std::string & lookup_name) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return findDescLocked(lookup_name).derived_class;
}

template<class T>
std::string ClassLoader<T>::getBaseClassType() const
{
  return base_class_;
}

template<class T>
std::string ClassLoader<T>::getClassLibraryPath(const std::string & lookup_name) const
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  try {
    return ensureResolvedLocked(desc);
  } catch (const LibraryLoadException &) {
    // 查询接口不抛出解析失败：返回清单原始声明值
    // Query interfaces do not throw on resolution failure: return the raw manifest value
    return desc.library_path;
  }
}

template<class T>
std::string ClassLoader<T>::getPluginManifestPath(const std::string & lookup_name) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return findDescLocked(lookup_name).manifest_path;
}

template<class T>
std::vector<std::string> ClassLoader<T>::getClassDependencies(
  const std::string & lookup_name) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return findDescLocked(lookup_name).dependencies;
}

template<class T>
bool ClassLoader<T>::isClassAvailable(const std::string & lookup_name) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return classes_available_.find(lookup_name) != classes_available_.end();
}

template<class T>
bool ClassLoader<T>::isClassLoaded(const std::string & lookup_name) const
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  try {
    return loader_->isLibraryLoaded(ensureResolvedLocked(desc));
  } catch (const LibraryLoadException &) {
    return false;
  }
}

template<class T>
std::vector<std::string> ClassLoader<T>::getRegisteredLibraries() const
{
  return loader_->getRegisteredLibraries();
}

// ============================================================================
// 库生命周期
// Library lifecycle
// ============================================================================

template<class T>
void ClassLoader<T>::loadLibraryForClass(const std::string & lookup_name)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  loader_->loadLibrary(ensureResolvedLocked(desc));
}

template<class T>
int ClassLoader<T>::unloadLibraryForClass(const std::string & lookup_name)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  const PluginDesc & desc = findDescLocked(lookup_name);
  return loader_->unloadLibrary(ensureResolvedLocked(desc));
}

}  // namespace pluginkit

#endif  // PLUGINKIT__CLASS_LOADER_IMP_HPP_
