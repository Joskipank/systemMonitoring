cmake_minimum_required(VERSION 3.14...3.27)

project(SysMonBackend LANGUAGES CXX)

file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp")

add_executable(sysmon-server ${sources})
set_target_properties(sysmon-server PROPERTIES OUTPUT_NAME "sysmon-server")

target_include_directories(sysmon-server PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(sysmon-server PRIVATE sysmon::sysmon)

# Сокеты Winsock на Windows.
if(WIN32)
  target_link_libraries(sysmon-server PRIVATE ws2_32)
endif()
