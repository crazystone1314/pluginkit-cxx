#include "pluginkit/multi_library_class_loader.hpp"

#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/logger.hpp"

namespace pluginkit
{

namespace
{

/// 用于日志与异常展示的库名（宿主内建显示为 <in-process>）
/// Library name for logs and exceptions (in-process displays as <in-process>)
std::string displayName(const std::string & absolute_path)
{
  return absolute_path.empty() ? std::string("<in-process>") : absolute_path;
}

}  // namespace

MultiLibraryClassLoader::MultiLibraryClassLoader() = default;

MultiLibraryClassLoader::~MultiLibraryClassLoader()
{
  std::unique_lock<std::shared_mutex> lock(mutex_);
  // 先清空工厂快照再卸载，防止悬垂
  // Clear the factory snapshots before unloading to prevent dangling pointers
  for (auto & [path, entry] : libraries_) {
    entry.factories.clear();
  }
  libraries_.clear();
}

void MultiLibraryClassLoader::loadLibrary(const std::string & absolute_path)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);

  const auto it = libraries_.find(absolute_path);
  if (it != libraries_.end()) {
    ++it->second.ref_count;
    detail::log(
      LogLevel::Debug,
      "Library ref count increased: " + displayName(absolute_path) + " -> " +
      std::to_string(it->second.ref_count));
    return;
  }

  // 先在本地构造完整条目，全部成功后才插入（异常安全：失败不残留半加载状态）
  // Build the complete entry locally first and insert only after everything succeeds
  // (exception safety: no half-loaded state is left behind on failure)
  LibraryEntry entry;
  if (!absolute_path.empty()) {
    entry.library = std::make_unique<SharedLibrary>(absolute_path);
  }
  const RegistryAccessor accessor = resolveRegistryAccessor(absolute_path, entry.library.get());
  entry.factories = accessor().all();
  for (impl::AbstractMetaObjectBase * factory : entry.factories) {
    factory->setAssociatedLibraryPath(absolute_path);
  }
  entry.ref_count = 1;

  detail::log(
    LogLevel::Info,
    "Loaded plugin library: " + displayName(absolute_path) + " (" +
    std::to_string(entry.factories.size()) + " factories)");
  libraries_.emplace(absolute_path, std::move(entry));
}

int MultiLibraryClassLoader::unloadLibrary(const std::string & absolute_path)
{
  std::unique_lock<std::shared_mutex> lock(mutex_);

  const auto it = libraries_.find(absolute_path);
  if (it == libraries_.end()) {
    throw LibraryUnloadException(
      "Library not loaded, cannot unload: " + displayName(absolute_path));
  }
  if (--it->second.ref_count > 0) {
    detail::log(
      LogLevel::Debug,
      "Library ref count decreased: " + displayName(absolute_path) + " -> " +
      std::to_string(it->second.ref_count));
    return it->second.ref_count;
  }
  // 先清空工厂快照，再卸载库（防止快照悬垂）
  // Clear the factory snapshot first, then unload the library (prevents a dangling snapshot)
  it->second.factories.clear();
  libraries_.erase(it);
  detail::log(LogLevel::Info, "Unloaded plugin library: " + displayName(absolute_path));
  return 0;
}

bool MultiLibraryClassLoader::isLibraryLoaded(const std::string & absolute_path) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  return libraries_.find(absolute_path) != libraries_.end();
}

std::vector<std::string> MultiLibraryClassLoader::getRegisteredLibraries() const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  std::vector<std::string> paths;
  paths.reserve(libraries_.size());
  for (const auto & [path, entry] : libraries_) {
    paths.push_back(path);
  }
  return paths;
}

impl::AbstractMetaObjectBase * MultiLibraryClassLoader::getMetaObject(
  const std::string & base_class,
  const std::string & derived_class) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  for (const auto & [path, entry] : libraries_) {
    for (impl::AbstractMetaObjectBase * factory : entry.factories) {
      if (factory->baseClassName() == base_class &&
        factory->derivedClassName() == derived_class)
      {
        return factory;
      }
    }
  }
  return nullptr;
}

std::vector<impl::AbstractMetaObjectBase *> MultiLibraryClassLoader::getMetaObjectsForLibrary(
  const std::string & absolute_path) const
{
  std::shared_lock<std::shared_mutex> lock(mutex_);
  const auto it = libraries_.find(absolute_path);
  if (it == libraries_.end()) {
    return {};
  }
  return it->second.factories;
}

MultiLibraryClassLoader::RegistryAccessor MultiLibraryClassLoader::resolveRegistryAccessor(
  const std::string & absolute_path, const SharedLibrary * library)
{
  void * symbol = nullptr;
  if (library == nullptr) {
    symbol = loadGlobalSymbol(impl::kRegistryAccessorSymbol);
    if (symbol == nullptr) {
      throw LibraryLoadException(
        "In-process plugin registry accessor not found: "
        "no pluginkit plugin has been registered by the host");
    }
  } else {
    try {
      symbol = library->loadSymbol(impl::kRegistryAccessorSymbol);
    } catch (const LibraryLoadException & e) {
      throw LibraryLoadException(
        "Registry accessor symbol not found: " + std::string(impl::kRegistryAccessorSymbol) +
        " (not a pluginkit plugin library?): " + absolute_path + "\n" + e.what());
    }
  }
  return reinterpret_cast<RegistryAccessor>(symbol);
}

}  // namespace pluginkit
