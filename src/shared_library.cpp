#include "pluginkit/shared_library.hpp"

#include <string>
#include <utility>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/logger.hpp"

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace pluginkit
{

namespace
{

/// 最近一次 OS 错误的可读描述
/// Human-readable description of the most recent OS error
std::string lastOsError()
{
#if defined(_WIN32)
  const DWORD code = GetLastError();
  wchar_t * buffer = nullptr;
  const DWORD length = FormatMessageW(
    FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
    FORMAT_MESSAGE_IGNORE_INSERTS,
    nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
    reinterpret_cast<wchar_t *>(&buffer), 0, nullptr);
  std::string message;
  if (length > 0 && buffer != nullptr) {
    std::wstring wide(buffer, length);
    while (!wide.empty() && (wide.back() == L'\n' || wide.back() == L'\r')) {
      wide.pop_back();
    }
    const int size = WideCharToMultiByte(
      CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size > 0) {
      message.resize(static_cast<std::size_t>(size));
      WideCharToMultiByte(
        CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
        message.data(), size, nullptr, nullptr);
    }
    LocalFree(buffer);
  }
  if (message.empty()) {
    message = "Windows error code " + std::to_string(code);
  }
  return message;
#else
  const char * error = dlerror();
  return error != nullptr ? std::string(error) : std::string("unknown dlopen error");
#endif
}

}  // namespace

SharedLibrary::SharedLibrary(const std::filesystem::path & path)
: path_(path)
{
  detail::log(LogLevel::Debug, "Loading shared library: " + path_.string());
#if defined(_WIN32)
  handle_ = LoadLibraryExW(path_.c_str(), nullptr, 0);
#else
  handle_ = dlopen(path_.c_str(), RTLD_LAZY | RTLD_LOCAL);
#endif
  if (handle_ == nullptr) {
    throw LibraryLoadException(
      "Failed to load shared library: " + path_.string() + " (" + lastOsError() + ")");
  }
}

SharedLibrary::~SharedLibrary()
{
  close();
}

SharedLibrary::SharedLibrary(SharedLibrary && other) noexcept
: path_(std::move(other.path_)), handle_(other.handle_)
{
  other.handle_ = nullptr;
}

SharedLibrary & SharedLibrary::operator=(SharedLibrary && other) noexcept
{
  if (this != &other) {
    close();
    path_ = std::move(other.path_);
    handle_ = other.handle_;
    other.handle_ = nullptr;
  }
  return *this;
}

void SharedLibrary::close() noexcept
{
  if (handle_ == nullptr) {
    return;
  }
  detail::log(LogLevel::Debug, "Unloading shared library: " + path_.string());
#if defined(_WIN32)
  FreeLibrary(static_cast<HMODULE>(handle_));
#else
  dlclose(handle_);
#endif
  handle_ = nullptr;
}

void * SharedLibrary::loadSymbol(std::string_view name) const
{
  if (handle_ == nullptr) {
    throw LibraryLoadException("Library not loaded: " + path_.string());
  }
  const std::string symbol(name);
#if defined(_WIN32)
  const FARPROC address = GetProcAddress(static_cast<HMODULE>(handle_), symbol.c_str());
  if (address == nullptr) {
    throw LibraryLoadException(
      "Symbol lookup failed: " + symbol + " (library " + path_.string() + ", " +
      lastOsError() + ")");
  }
  return reinterpret_cast<void *>(address);
#else
  dlerror();  // 清除可能残留的错误状态 / clear any stale error state
  void * address = dlsym(handle_, symbol.c_str());
  if (address == nullptr) {
    throw LibraryLoadException(
      "Symbol lookup failed: " + symbol + " (library " + path_.string() + ", " +
      lastOsError() + ")");
  }
  return address;
#endif
}

void * loadGlobalSymbol(std::string_view name)
{
  const std::string symbol(name);
#if defined(_WIN32)
  const FARPROC address = GetProcAddress(GetModuleHandleW(nullptr), symbol.c_str());
  return address != nullptr ? reinterpret_cast<void *>(address) : nullptr;
#else
  dlerror();
  return dlsym(RTLD_DEFAULT, symbol.c_str());
#endif
}

}  // namespace pluginkit
