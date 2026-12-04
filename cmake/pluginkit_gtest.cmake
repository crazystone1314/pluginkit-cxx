# GoogleTest 作为 thirdparty submodule 引入，仅用于测试构建。
# GoogleTest is consumed as a thirdparty submodule for test builds only.
include_guard(GLOBAL)

set(PLUGINKIT_GTEST_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/gtest")

if(NOT EXISTS "${PLUGINKIT_GTEST_ROOT}/googletest/CMakeLists.txt")
  message(FATAL_ERROR
    "GoogleTest submodule is not initialized.\n"
    "Run: git submodule update --init --recursive thirdparty/gtest/googletest")
endif()

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

include("${PLUGINKIT_GTEST_ROOT}/build-gtest.cmake")
