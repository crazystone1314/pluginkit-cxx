// 测试用普通动态库：仅导出 C 函数，不含插件注册表（SharedLibrary 测试用）

#include "pluginkit/visibility_control.hpp"

extern "C" PLUGINKIT_PLUGIN_EXPORT int pluginkit_test_add(int a, int b)
{
  return a + b;
}

extern "C" PLUGINKIT_PLUGIN_EXPORT const char * pluginkit_test_greeting()
{
  return "hello-from-shared-obj";
}
