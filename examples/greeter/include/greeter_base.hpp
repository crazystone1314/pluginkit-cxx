#ifndef PLUGINKIT_EXAMPLES__GREETER_BASE_HPP_
#define PLUGINKIT_EXAMPLES__GREETER_BASE_HPP_

#include <string>

// 示例插件基类：插件库与宿主共享同一头文件
// Example plugin base class: shared between the plugin library and the host

namespace examples
{

class Greeter
{
public:
  virtual ~Greeter() = default;
  virtual std::string greet() const = 0;
};

}  // namespace examples

#endif  // PLUGINKIT_EXAMPLES__GREETER_BASE_HPP_
