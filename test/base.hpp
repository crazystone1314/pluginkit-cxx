#ifndef PLUGINKIT_TEST__BASE_HPP_
#define PLUGINKIT_TEST__BASE_HPP_

#include <string>

// 测试用插件基类：宿主与插件共享同一头文件
// Plugin base classes for tests: shared between the host and the plugins

namespace test_base
{

class Fubar
{
public:
  virtual ~Fubar() = default;
  virtual std::string name() const = 0;
};

/// 第二个接口，用于验证多基类注册
/// Second interface, used to verify multi-base registration
class Named
{
public:
  virtual ~Named() = default;
  virtual std::string label() const = 0;
};

}  // namespace test_base

#endif  // PLUGINKIT_TEST__BASE_HPP_
