# 插件库：符号隐藏与清单安装由 pluginkit_export_plugin_description_file 自动完成
# Plugin library: symbol hiding and manifest installation are handled by pluginkit_export_plugin_description_file

add_library(greeter_plugins SHARED src/greeter_plugins.cpp)
target_include_directories(greeter_plugins PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

pluginkit_export_plugin_description_file(greeter_plugins greeter.plugin.json)

# 插件库本体安装到 lib/（运行时经清单目录/exe 相邻 lib 解析）
# Install the plugin library itself into lib/ (resolved at runtime via the manifest directory / lib next to the executable)
install(TARGETS greeter_plugins
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)
