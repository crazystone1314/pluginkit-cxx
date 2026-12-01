add_executable(pluginkit_list_plugins list_plugins.cpp)
target_link_libraries(pluginkit_list_plugins PRIVATE pluginkit::pluginkit)

if(MSVC)
  target_compile_options(pluginkit_list_plugins PRIVATE /W4 /utf-8)
else()
  target_compile_options(pluginkit_list_plugins PRIVATE -Wall -Wextra)
endif()

install(TARGETS pluginkit_list_plugins
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
