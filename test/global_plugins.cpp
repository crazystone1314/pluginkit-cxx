// 宿主内建插件：直接编译进测试可执行文件
// 测试可执行文件需 ENABLE_EXPORTS（POSIX -> -rdynamic）使访问函数进入动态符号表

#include <string>

#include "pluginkit/register_macro.hpp"
#include "base.hpp"

namespace test_global
{

class GlobalGreeter : public test_base::Fubar
{
public:
  std::string name() const override {return "test_global::GlobalGreeter";}
};

}  // namespace test_global

PLUGINKIT_EXPORT_CLASS(test_global::GlobalGreeter, test_base::Fubar)
