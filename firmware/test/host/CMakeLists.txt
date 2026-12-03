# Тестове на компютър – чистата логика без ESP-IDF и AgIsoStack++
cmake_minimum_required(VERSION 3.16)
project(planter_monitor_host_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(MAIN ${CMAKE_CURRENT_LIST_DIR}/../../main)

add_executable(test_monitor
  test_monitor.cpp
  ${MAIN}/logic/seed_monitor.cpp
  ${MAIN}/logic/seed_sim.cpp
  ${MAIN}/logic/speed_select.cpp
  ${MAIN}/ui/texts.cpp
  ${MAIN}/ui/vt_screen.cpp)
target_include_directories(test_monitor PRIVATE ${MAIN})
target_compile_options(test_monitor PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

enable_testing()
add_test(NAME monitor COMMAND test_monitor)
