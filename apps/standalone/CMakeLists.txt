cmake_minimum_required(VERSION 3.14...3.27)

project(SysMonCli LANGUAGES CXX)

file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp")

add_executable(sysmon-cli ${sources})
set_target_properties(sysmon-cli PROPERTIES OUTPUT_NAME "sysmon-cli")
target_link_libraries(sysmon-cli PRIVATE sysmon::sysmon)
