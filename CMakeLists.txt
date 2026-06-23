cmake_minimum_required(VERSION 3.14...3.27)

project(
  SysMon
  VERSION 1.0.0
  DESCRIPTION "Cross-platform system monitoring: core metrics, log analytics, web UI"
  LANGUAGES CXX
)

# ---- Запрет in-source сборки ----
if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not allowed. Use a separate build directory.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- Библиотека: ядро (Dev 1) + аналитика (Dev 2) ----
# Оба файла SystemCollector_* защищены #ifdef, поэтому компилируются оба:
# «чужой» платформенный файл превращается в пустую единицу трансляции.
file(GLOB_RECURSE SYSMON_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp")
file(GLOB_RECURSE SYSMON_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp")

add_library(sysmon ${SYSMON_SOURCES} ${SYSMON_HEADERS})
add_library(sysmon::sysmon ALIAS sysmon)

target_include_directories(sysmon PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(sysmon PUBLIC cxx_std_17)

find_package(Threads REQUIRED)
target_link_libraries(sysmon PUBLIC Threads::Threads)

if(MSVC)
  target_compile_options(sysmon PUBLIC /permissive- /W3)
else()
  target_compile_options(sysmon PRIVATE -Wall -Wextra)
endif()

# ---- Приложения ----
option(SYSMON_BUILD_APPS "Build backend server and standalone CLI" ON)
if(SYSMON_BUILD_APPS)
  add_subdirectory(apps/standalone)
  add_subdirectory(apps/backend)
endif()
