add_executable(greeter_host src/main.cpp)
target_include_directories(greeter_host PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../greeter/include)
target_link_libraries(greeter_host PRIVATE pluginkit::pluginkit)

install(TARGETS greeter_host RUNTIME DESTINATION bin)
