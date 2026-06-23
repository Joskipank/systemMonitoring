cmake_minimum_required(VERSION 3.16)

# Сборка «всё сразу»: библиотека sysmon + CLI + веб-сервер.
# Используется как единая точка входа для CI и локальной сборки:
#   cmake -S all -B build && cmake --build build
project(SysMonAll LANGUAGES CXX)

# Принудительно включаем приложения и подключаем корневой проект.
set(SYSMON_BUILD_APPS ON CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_BINARY_DIR}/sysmon")
