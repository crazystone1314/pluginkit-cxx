// 示例插件实现：默认构造 + 带参构造
// Example plugin implementations: default constructor + constructor with arguments

#include <string>
#include <utility>

#include "greeter_base.hpp"
#include "pluginkit/register_macro.hpp"

namespace examples
{

class EnglishGreeter : public Greeter
{
public:
  std::string greet() const override {return "Hello";}
};

class LoudGreeter : public Greeter
{
public:
  explicit LoudGreeter(std::string suffix)
  : suffix_(std::move(suffix)) {}

  std::string greet() const override {return "HELLO" + suffix_;}

private:
  std::string suffix_;
};

}  // namespace examples

PLUGINKIT_EXPORT_CLASS(examples::EnglishGreeter, examples::Greeter)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(examples::LoudGreeter, examples::Greeter, (std::string))
