// 测试用普通动态库：仅导出 C 函数，不含插件注册表（SharedLibrary 测试用）
// Plain test shared library: exports only C functions without a plugin registry (for SharedLibrary tests)

#include "pluginkit/visibility_control.hpp"

extern "C" PLUGINKIT_PLUGIN_EXPORT int pluginkit_test_add(int a, int b)
{
  return a + b;
}

extern "C" PLUGINKIT_PLUGIN_EXPORT const char * pluginkit_test_greeting()
{
  return "hello-from-shared-obj";
}
