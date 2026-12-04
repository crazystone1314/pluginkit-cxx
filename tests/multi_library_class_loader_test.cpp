#include <gtest/gtest.h>

#include <string>
#include <tuple>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/meta_object.hpp"
#include "pluginkit/multi_library_class_loader.hpp"
#include "base.hpp"

namespace
{

using pluginkit::impl::AbstractMetaObjectBase;
using pluginkit::impl::fullTypeName;
using pluginkit::LibraryLoadException;
using pluginkit::LibraryUnloadException;
using pluginkit::MultiLibraryClassLoader;

constexpr const char * kPluginsPath = PLUGINKIT_TEST_PLUGINS1_PATH;
constexpr const char * kNonPluginPath = PLUGINKIT_TEST_SHARED_OBJ_PATH;

TEST(MultiLibraryClassLoader, LoadFindCreateUnload)
{
  MultiLibraryClassLoader loader;
  EXPECT_FALSE(loader.isLibraryLoaded(kPluginsPath));

  loader.loadLibrary(kPluginsPath);
  EXPECT_TRUE(loader.isLibraryLoaded(kPluginsPath));
  ASSERT_EQ(1u, loader.getRegisteredLibraries().size());
  EXPECT_EQ(kPluginsPath, loader.getRegisteredLibraries()[0]);

  // 工厂查询：按 (base_class, derived_class)
  // Factory lookup by (base_class, derived_class)
  AbstractMetaObjectBase * foo = loader.getMetaObject(
    fullTypeName<test_base::Fubar>(), "test_plugins1::Foo");
  ASSERT_NE(nullptr, foo);
  EXPECT_EQ(kPluginsPath, foo->associatedLibraryPath());
  EXPECT_EQ(fullTypeName<test_base::Fubar>(), foo->baseClassName());
  EXPECT_EQ("test_plugins1::Foo", foo->derivedClassName());

  // 默认构造创建
  // Creation through the default constructor
  std::tuple<> no_args;
  auto * foo_instance = static_cast<test_base::Fubar *>(foo->createRaw(&no_args));
  ASSERT_NE(nullptr, foo_instance);
  EXPECT_EQ("test_plugins1::Foo", foo_instance->name());
  delete foo_instance;

  // 构造参数签名校验：无参与带各参
  // Constructor-argument signature checks: no args and with args
  EXPECT_TRUE(foo->ctorArgsSignature().empty());

  // 带参构造创建
  // Creation through the constructor with arguments
  AbstractMetaObjectBase * bar = loader.getMetaObject(
    fullTypeName<test_base::Fubar>(), "test_plugins1::Bar");
  ASSERT_NE(nullptr, bar);
  EXPECT_EQ(
    pluginkit::impl::makeCtorArgsSignature<std::string>(), bar->ctorArgsSignature());
  std::tuple<std::string> bar_args{"!"};
  auto * bar_instance = static_cast<test_base::Fubar *>(bar->createRaw(&bar_args));
  ASSERT_NE(nullptr, bar_instance);
  EXPECT_EQ("test_plugins1::Bar!", bar_instance->name());
  delete bar_instance;

  // 多基类注册：同一派生类在两个基类名下各有一个工厂
  // Multi-base registration: the same derived class has one factory under each base class
  AbstractMetaObjectBase * widget_via_fubar = loader.getMetaObject(
    fullTypeName<test_base::Fubar>(), "test_plugins1::Widget");
  AbstractMetaObjectBase * widget_via_named = loader.getMetaObject(
    fullTypeName<test_base::Named>(), "test_plugins1::Widget");
  ASSERT_NE(nullptr, widget_via_fubar);
  ASSERT_NE(nullptr, widget_via_named);
  EXPECT_NE(widget_via_fubar, widget_via_named);
  auto * widget_instance =
    static_cast<test_base::Named *>(widget_via_named->createRaw(&no_args));
  ASSERT_NE(nullptr, widget_instance);
  EXPECT_EQ("widget-label", widget_instance->label());
  delete widget_instance;

  // 未知基类/派生类返回 nullptr
  // Unknown base/derived classes return nullptr
  EXPECT_EQ(nullptr, loader.getMetaObject("no::SuchBase", "test_plugins1::Foo"));
  EXPECT_EQ(nullptr, loader.getMetaObject(fullTypeName<test_base::Fubar>(), "no::Such"));

  // 引用计数：加载两次，卸载一次仍加载中
  // Reference counting: load twice, one unload keeps it loaded
  loader.loadLibrary(kPluginsPath);
  EXPECT_EQ(1, loader.unloadLibrary(kPluginsPath));
  EXPECT_TRUE(loader.isLibraryLoaded(kPluginsPath));
  EXPECT_EQ(0, loader.unloadLibrary(kPluginsPath));
  EXPECT_FALSE(loader.isLibraryLoaded(kPluginsPath));

  // 卸载未加载的库
  // Unloading a library that is not loaded
  EXPECT_THROW(loader.unloadLibrary(kPluginsPath), LibraryUnloadException);
}

TEST(MultiLibraryClassLoader, MetaObjectsForLibrary)
{
  MultiLibraryClassLoader loader;
  EXPECT_TRUE(loader.getMetaObjectsForLibrary(kPluginsPath).empty());

  loader.loadLibrary(kPluginsPath);
  const auto factories = loader.getMetaObjectsForLibrary(kPluginsPath);
  // Foo×1 + Bar×1 + Widget×2（两个基类各一个工厂）
  // Foo x1 + Bar x1 + Widget x2 (one factory per base class)
  EXPECT_EQ(4u, factories.size());
  loader.unloadLibrary(kPluginsPath);
}

TEST(MultiLibraryClassLoader, LibraryWithoutRegistryThrows)
{
  MultiLibraryClassLoader loader;
  EXPECT_THROW(loader.loadLibrary(kNonPluginPath), LibraryLoadException);
  // 失败不残留半加载状态
  // A failure leaves no half-loaded state behind
  EXPECT_FALSE(loader.isLibraryLoaded(kNonPluginPath));
  EXPECT_TRUE(loader.getRegisteredLibraries().empty());
}

TEST(MultiLibraryClassLoader, MissingLibraryThrows)
{
  MultiLibraryClassLoader loader;
  EXPECT_THROW(
    loader.loadLibrary("definitely_missing_plugin_library_xyz"),
    LibraryLoadException);
}

TEST(MultiLibraryClassLoader, InProcessWithoutRegistrationThrows)
{
  // 测试进程内没有手工导出注册表访问函数（可执行文件不导出该符号），
  // The test process does not export the registry accessor manually (the executable exports no such symbol),
  // 因此宿主内建加载应失败并给出清晰错误
  // so in-process loading must fail with a clear error
  MultiLibraryClassLoader loader;
  EXPECT_THROW(loader.loadLibrary(""), LibraryLoadException);
}

}  // namespace
