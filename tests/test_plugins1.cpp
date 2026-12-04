// 测试用插件库：使用注册宏导出插件
// Plugin library for tests: plugins exported through the registration macros
// 覆盖：默认构造、带参构造、多基类注册、自动生成的注册表访问函数
// Covers: default construction, construction with args, multi-base registration, auto-generated registry accessor

#include <string>
#include <utility>

#include "pluginkit/register_macro.hpp"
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

class Widget : public test_base::Fubar, public test_base::Named
{
public:
  std::string name() const override {return "test_plugins1::Widget";}
  std::string label() const override {return "widget-label";}
};

}  // namespace test_plugins1

PLUGINKIT_EXPORT_CLASS(test_plugins1::Foo, test_base::Fubar)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(test_plugins1::Bar, test_base::Fubar, (std::string))
PLUGINKIT_EXPORT_CLASS_MULTI_BASE(test_plugins1::Widget, (test_base::Fubar, test_base::Named))
