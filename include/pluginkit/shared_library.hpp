#ifndef PLUGINKIT__SHARED_LIBRARY_HPP_
#define PLUGINKIT__SHARED_LIBRARY_HPP_

#include <filesystem>
#include <string_view>

#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{

/// 跨平台动态库 RAII 封装
///
/// - POSIX：dlopen(RTLD_LAZY | RTLD_LOCAL) / dlsym / dlclose
///   RTLD_LOCAL 保证插件符号不进入宿主全局符号空间
/// - Windows：LoadLibraryExW / GetProcAddress / FreeLibrary
///
/// 构造与 loadSymbol 失败时抛 LibraryLoadException（携带 OS 错误原文）。
/// Cross-platform RAII wrapper for dynamic libraries
///
/// - POSIX: dlopen(RTLD_LAZY | RTLD_LOCAL) / dlsym / dlclose
///   RTLD_LOCAL keeps plugin symbols out of the host's global symbol space
/// - Windows: LoadLibraryExW / GetProcAddress / FreeLibrary
///
/// The constructor and loadSymbol throw LibraryLoadException on failure (carrying the raw OS error).
class PLUGINKIT_PUBLIC SharedLibrary
{
public:
  explicit SharedLibrary(const std::filesystem::path & path);
  ~SharedLibrary();

  SharedLibrary(SharedLibrary && other) noexcept;
  SharedLibrary & operator=(SharedLibrary && other) noexcept;
  SharedLibrary(const SharedLibrary &) = delete;
  SharedLibrary & operator=(const SharedLibrary &) = delete;

  /// 查找符号；失败抛 LibraryLoadException
  /// Look up a symbol; throws LibraryLoadException on failure
  void * loadSymbol(std::string_view name) const;

  const std::filesystem::path & path() const noexcept {return path_;}

private:
  void close() noexcept;

  std::filesystem::path path_;
  void * handle_ = nullptr;
};

/// 在宿主进程全局符号中查找（宿主内建插件注册表用）
///
/// 未找到返回 nullptr，不抛异常：
/// - POSIX：dlsym(RTLD_DEFAULT, name)
/// - Windows：GetModuleHandle(nullptr) + GetProcAddress
/// Look up a symbol in the host process's global symbols (for the in-process plugin registry)
///
/// Returns nullptr when not found; never throws:
/// - POSIX: dlsym(RTLD_DEFAULT, name)
/// - Windows: GetModuleHandle(nullptr) + GetProcAddress
PLUGINKIT_PUBLIC void * loadGlobalSymbol(std::string_view name);

}  // namespace pluginkit

#endif  // PLUGINKIT__SHARED_LIBRARY_HPP_
