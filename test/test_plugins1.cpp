// 测试用插件库：手工注册两个工厂并导出注册表访问函数
// （M3 的 PLUGINKIT_EXPORT_CLASS 宏将自动生成等价代码）

#include <string>
#include <utility>

#include "pluginkit/meta_object.hpp"
#include "pluginkit/visibility_control.hpp"
#include "base.hpp"

namespace test_plugins1
{

class Foo : public test_base::Fubar
{
public:
  std::string name() const override {return "test_plugins1::Foo";}
};

class Bar : public test_base::Fubar
{
public:
  explicit Bar(std::string suffix)
  : suffix_(std::move(suffix)) {}

  std::string name() const override {return "test_plugins1::Bar" + suffix_;}

private:
  std::string suffix_;
};

namespace
{
pluginkit::impl::MetaObject<Foo, test_base::Fubar> g_meta_object_foo;
pluginkit::impl::MetaObject<Bar, test_base::Fubar, std::string> g_meta_object_bar;
}  // namespace

}  // namespace test_plugins1

extern "C" PLUGINKIT_PLUGIN_EXPORT const pluginkit::impl::MetaObjectRegistry &
pluginkit_get_meta_object_registry() noexcept
{
  return pluginkit::impl::getLocalRegistry();
}
