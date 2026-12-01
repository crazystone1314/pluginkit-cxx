#include "pluginkit/meta_object.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace pluginkit
{
namespace impl
{

struct AbstractMetaObjectBase::Impl
{
  std::string derived_class;
  std::string base_class;
  std::string typeid_base_class;
  std::string ctor_args_signature;
  std::string library_path;
};

AbstractMetaObjectBase::AbstractMetaObjectBase(
  std::string derived_class,
  std::string base_class,
  std::string typeid_base_class,
  std::string ctor_args_signature)
: impl_(std::make_unique<Impl>())
{
  impl_->derived_class = std::move(derived_class);
  impl_->base_class = std::move(base_class);
  impl_->typeid_base_class = std::move(typeid_base_class);
  impl_->ctor_args_signature = std::move(ctor_args_signature);
}

AbstractMetaObjectBase::~AbstractMetaObjectBase() = default;

const std::string & AbstractMetaObjectBase::derivedClassName() const noexcept
{
  return impl_->derived_class;
}

const std::string & AbstractMetaObjectBase::baseClassName() const noexcept
{
  return impl_->base_class;
}

const std::string & AbstractMetaObjectBase::typeidBaseClassName() const noexcept
{
  return impl_->typeid_base_class;
}

const std::string & AbstractMetaObjectBase::ctorArgsSignature() const noexcept
{
  return impl_->ctor_args_signature;
}

const std::string & AbstractMetaObjectBase::associatedLibraryPath() const noexcept
{
  return impl_->library_path;
}

void AbstractMetaObjectBase::setAssociatedLibraryPath(std::string library_path)
{
  impl_->library_path = std::move(library_path);
}

std::string extractTypeName(std::string_view pretty_function)
{
  std::string name;
  // GCC / Clang：__PRETTY_FUNCTION__ 形如
  //   "... fullTypeName() [with T = my_ns::Foo]"（GCC）
  //   "... fullTypeName() [T = my_ns::Foo]"（Clang）
  // GCC / Clang: __PRETTY_FUNCTION__ looks like
  //   "... fullTypeName() [with T = my_ns::Foo]" (GCC)
  //   "... fullTypeName() [T = my_ns::Foo]" (Clang)
  auto start = pretty_function.find("T = ");
  if (start != std::string_view::npos) {
    start += 4;
    const auto end = pretty_function.find(']', start);
    if (end != std::string_view::npos) {
      name = std::string(pretty_function.substr(start, end - start));
    }
  }
  // MSVC：__FUNCSIG__ 形如 "... fullTypeName<my_ns::Foo>(void)"
  // MSVC: __FUNCSIG__ looks like "... fullTypeName<my_ns::Foo>(void)"
  if (name.empty()) {
    start = pretty_function.find("fullTypeName<");
    if (start != std::string_view::npos) {
      start += std::string_view("fullTypeName<").size();
      const auto end = pretty_function.rfind('>');
      if (end != std::string_view::npos && end > start) {
        name = std::string(pretty_function.substr(start, end - start));
      }
    }
  }
  if (name.empty()) {
    return std::string(pretty_function);
  }
  // 去掉 MSVC 旧版本附加的 struct/class 前缀
  // Strip the struct/class prefix added by older MSVC versions
  for (const std::string_view prefix : {"struct ", "class "}) {
    if (name.substr(0, prefix.size()) == prefix) {
      name.erase(0, prefix.size());
      break;
    }
  }
  return name;
}

}  // namespace impl
}  // namespace pluginkit
