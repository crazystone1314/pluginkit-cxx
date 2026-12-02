#ifndef PLUGINKIT__META_OBJECT_HPP_
#define PLUGINKIT__META_OBJECT_HPP_

#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include "pluginkit/meta_object_registry.hpp"
#include "pluginkit/visibility_control.hpp"

namespace pluginkit
{
namespace impl
{

/// 从编译器函数签名宏中提取类型全名（供 fullTypeName 使用）
/// Extract the full type name from the compiler's function-signature macro (used by fullTypeName)
PLUGINKIT_PUBLIC std::string extractTypeName(std::string_view pretty_function);

/// 类型的全限定名（如 "my_ns::Foo"），与清单 type 字段一致
/// Fully-qualified type name (e.g. "my_ns::Foo"), consistent with the manifest's type field
template<class T>
std::string fullTypeName()
{
#if defined(_MSC_VER)
  return extractTypeName(__FUNCSIG__);
#else
  return extractTypeName(__PRETTY_FUNCTION__);
#endif
}

/// 零个构造参数的签名
/// Signature for zero constructor arguments
inline std::string makeCtorArgsSignature()
{
  return {};
}

/// 构造参数签名：各参数 typeid 名以 '|' 连接
///
/// 注册侧（MetaObject）与创建侧（ClassLoader）分别计算，
/// 运行时比对，防止宏声明与调用参数不一致导致的未定义行为。
/// typeid 忽略 cv/引用限定符，因此值类别不影响签名。
/// Constructor-argument signature: the typeid names of the arguments joined with '|'
///
/// The registering side (MetaObject) and the creating side (ClassLoader) compute it
/// independently and compare at runtime, preventing undefined behavior when the macro
/// declaration and the call-site arguments disagree.
/// typeid ignores cv/reference qualifiers, so value categories do not affect the signature.
template<class First, class ... Rest>
std::string makeCtorArgsSignature()
{
  std::string signature = typeid(First).name();
  if constexpr (sizeof...(Rest) > 0) {
    signature += '|';
    signature += makeCtorArgsSignature<Rest...>();
  }
  return signature;
}

/// 类型擦除的工厂基类
///
/// 全部类型信息以字符串携带（跨 DSO 安全）：
/// - typeid_base_class：typeid(B).name()，基类匹配用
/// - ctor_args_signature：构造参数签名，创建时校验用
/// Type-erased factory base class
///
/// All type information is carried as strings (cross-DSO safe):
/// - typeid_base_class: typeid(B).name(), used for base-class matching
/// - ctor_args_signature: constructor-argument signature, checked at creation time
class PLUGINKIT_PUBLIC AbstractMetaObjectBase
{
public:
  AbstractMetaObjectBase(
    std::string derived_class,
    std::string base_class,
    std::string typeid_base_class,
    std::string ctor_args_signature);
  virtual ~AbstractMetaObjectBase();

  AbstractMetaObjectBase(const AbstractMetaObjectBase &) = delete;
  AbstractMetaObjectBase & operator=(const AbstractMetaObjectBase &) = delete;

  const std::string & derivedClassName() const noexcept;
  const std::string & baseClassName() const noexcept;
  const std::string & typeidBaseClassName() const noexcept;
  const std::string & ctorArgsSignature() const noexcept;

  /// 工厂所属库的路径（加载时由 MultiLibraryClassLoader 设置）
  /// Path of the library owning this factory (set by MultiLibraryClassLoader at load time)
  const std::string & associatedLibraryPath() const noexcept;
  void setAssociatedLibraryPath(std::string library_path);

  /// 类型擦除创建入口：args_tuple 指向 std::tuple<Args...> 的地址
  /// Type-erased creation entry: args_tuple points to the address of a std::tuple<Args...>
  virtual void * createRaw(void * args_tuple) = 0;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

/// 具体工厂：插件库内静态实例，构造时自注册进本库注册表
///
/// 工厂析构为空操作（继承自基类默认析构），随库卸载整体消亡，
/// 不向注册表反注册，避免静态析构顺序问题。
/// Concrete factory: a static instance inside the plugin library that self-registers
/// into the local registry during construction
///
/// Factory destruction is a no-op (the base class's default destructor); factories die
/// together with the library unload and never unregister themselves, avoiding static
/// destruction order problems.
template<class C, class B, class ... Args>
class MetaObject final : public AbstractMetaObjectBase
{
public:
  MetaObject()
  : AbstractMetaObjectBase(
      fullTypeName<C>(), fullTypeName<B>(), typeid(B).name(), makeSignature())
  {
    static_assert(
      std::is_constructible_v<C, Args...>,
      "Plugin class must be constructible with the arguments declared at registration");
    getLocalRegistry().add(baseClassName(), derivedClassName(), this);
  }

  void * createRaw(void * args_tuple) override
  {
    auto & args = *static_cast<std::tuple<Args...> *>(args_tuple);
    return std::apply(
      [](auto && ... values) -> B * {
        return new C(std::forward<decltype(values)>(values)...);
      }, args);
  }

private:
  /// 空参数包时无法用 <> 调用非模板重载，此处分支处理
  /// With an empty parameter pack <> cannot select the non-template overload, so branch here
  static std::string makeSignature()
  {
    if constexpr (sizeof...(Args) > 0) {
      return makeCtorArgsSignature<Args...>();
    } else {
      return {};
    }
  }
};

}  // namespace impl
}  // namespace pluginkit

#endif  // PLUGINKIT__META_OBJECT_HPP_
