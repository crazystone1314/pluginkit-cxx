# 测试构建：GoogleTest 为仅测试期依赖
# 优先使用系统已安装的 GTest，否则通过 FetchContent 拉取
# Test build: GoogleTest is a test-time-only dependency.
# Prefer a system-installed GTest; otherwise fetch it through FetchContent.

find_package(GTest QUIET)
if(NOT GTest_FOUND)
  include(FetchContent)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endif()

# ---- 测试用动态库 ----
# 与真实插件构建一致：隐藏符号（保证每 DSO 持有独立注册表实例）
# ---- Test shared libraries ----
# Consistent with real plugin builds: hidden symbols (guarantees an independent registry per DSO)
add_library(pluginkit_test_shared_obj SHARED test_shared_obj.cpp)
add_library(pluginkit_test_plugins1 SHARED test_plugins1.cpp)

foreach(test_lib IN ITEMS pluginkit_test_shared_obj pluginkit_test_plugins1)
  target_link_libraries(${test_lib} PRIVATE pluginkit::pluginkit)
  target_include_directories(${test_lib} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  set_target_properties(${test_lib} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
  if(MSVC)
    target_compile_options(${test_lib} PRIVATE /W4 /utf-8)
  else()
    target_compile_options(${test_lib} PRIVATE -Wall -Wextra)
  endif()
endforeach()

# ---- 测试可执行目标 ----
# ---- Test executable targets ----
function(pluginkit_add_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE pluginkit::pluginkit GTest::gtest_main)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${name} PRIVATE
    PLUGINKIT_TEST_SHARED_OBJ_PATH="$<TARGET_FILE:pluginkit_test_shared_obj>"
    PLUGINKIT_TEST_PLUGINS1_PATH="$<TARGET_FILE:pluginkit_test_plugins1>")
  if(MSVC)
    target_compile_options(${name} PRIVATE /W4 /utf-8)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra)
  endif()
  add_dependencies(${name} pluginkit_test_shared_obj pluginkit_test_plugins1)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

pluginkit_add_test(json_test json_test.cpp)
pluginkit_add_test(logger_test logger_test.cpp)
pluginkit_add_test(shared_library_test shared_library_test.cpp)
pluginkit_add_test(multi_library_class_loader_test multi_library_class_loader_test.cpp)
pluginkit_add_test(plugin_manifest_test plugin_manifest_test.cpp)
pluginkit_add_test(manifest_locator_test manifest_locator_test.cpp)
pluginkit_add_test(class_loader_test class_loader_test.cpp)

# 宿主内建插件测试：测试可执行文件自身注册插件并导出注册表访问函数
# ENABLE_EXPORTS：POSIX 下追加 -rdynamic，使弱符号进入动态符号表（dlsym(RTLD_DEFAULT) 可寻）
# In-process plugin test: the test executable itself registers plugins and exports the registry accessor.
# ENABLE_EXPORTS adds -rdynamic on POSIX so the weak symbol lands in the dynamic symbol table
# (locatable via dlsym(RTLD_DEFAULT)).
pluginkit_add_test(class_loader_inprocess_test class_loader_inprocess_test.cpp global_plugins.cpp)
set_target_properties(class_loader_inprocess_test PROPERTIES ENABLE_EXPORTS ON)
target_compile_definitions(class_loader_inprocess_test PRIVATE
  PLUGINKIT_TEST_INPROCESS_MANIFEST="${CMAKE_CURRENT_SOURCE_DIR}/manifests/in_process.plugin.json")
