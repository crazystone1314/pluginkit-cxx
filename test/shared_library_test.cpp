#include <gtest/gtest.h>

#include <utility>

#include "pluginkit/exceptions.hpp"
#include "pluginkit/shared_library.hpp"

namespace
{

using pluginkit::LibraryLoadException;
using pluginkit::SharedLibrary;

TEST(SharedLibrary, LoadAndResolveSymbols)
{
  SharedLibrary library{PLUGINKIT_TEST_SHARED_OBJ_PATH};

  using AddFn = int (*)(int, int);
  const auto add = reinterpret_cast<AddFn>(library.loadSymbol("pluginkit_test_add"));
  EXPECT_EQ(5, add(2, 3));

  using GreetingFn = const char * (*)();
  const auto greeting =
    reinterpret_cast<GreetingFn>(library.loadSymbol("pluginkit_test_greeting"));
  EXPECT_STREQ("hello-from-shared-obj", greeting());
}

TEST(SharedLibrary, MissingLibraryThrows)
{
  EXPECT_THROW(
    SharedLibrary{"definitely_missing_plugin_library_xyz"},
    LibraryLoadException);
}

TEST(SharedLibrary, MissingSymbolThrows)
{
  SharedLibrary library{PLUGINKIT_TEST_SHARED_OBJ_PATH};
  EXPECT_THROW(library.loadSymbol("no_such_symbol_at_all"), LibraryLoadException);
}

TEST(SharedLibrary, MoveSemantics)
{
  SharedLibrary library{PLUGINKIT_TEST_SHARED_OBJ_PATH};
  SharedLibrary moved{std::move(library)};
  using AddFn = int (*)(int, int);
  const auto add = reinterpret_cast<AddFn>(moved.loadSymbol("pluginkit_test_add"));
  EXPECT_EQ(3, add(1, 2));
}

}  // namespace
