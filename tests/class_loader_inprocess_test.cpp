#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "pluginkit/class_loader.hpp"
#include "base.hpp"

namespace
{

using pluginkit::ClassLoader;
using TestLoader = ClassLoader<test_base::Fubar>;

constexpr const char * kInProcessManifest = PLUGINKIT_TEST_INPROCESS_MANIFEST;

TEST(ClassLoaderInProcess, CreatesInstanceFromHostRegistry)
{
  TestLoader loader("test_base::Fubar", {kInProcessManifest});

  ASSERT_TRUE(loader.isClassAvailable("inproc/global"));
  EXPECT_EQ("test_global::GlobalGreeter", loader.getClassType("inproc/global"));
  EXPECT_EQ("", loader.getClassLibraryPath("inproc/global"));  // 宿主内建 / in-process

  auto instance = loader.createSharedInstance("inproc/global");
  ASSERT_NE(nullptr, instance);
  EXPECT_EQ("test_global::GlobalGreeter", instance->name());

  // 宿主内建库以空串登记
  // The in-process library is registered under an empty string
  const std::vector<std::string> libraries = loader.getRegisteredLibraries();
  ASSERT_EQ(1u, libraries.size());
  EXPECT_EQ("", libraries[0]);
  EXPECT_TRUE(loader.isClassLoaded("inproc/global"));

  instance.reset();
  EXPECT_FALSE(loader.isClassLoaded("inproc/global"));
  EXPECT_TRUE(loader.getRegisteredLibraries().empty());
}

}  // namespace
