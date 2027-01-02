# Host build: the core logic, its tests, and the screen simulator.
# The firmware for the display board is a separate ESP-IDF project in firmware/.
cmake_minimum_required(VERSION 3.16)
project(dead_center C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(DC_BUILD_SIM "Build the screen simulator (fetches LVGL)" ON)
option(DC_SANITIZE "Build with address and undefined-behavior sanitizers" OFF)

# The machine this build is for: the id of a profile in machines/.
set(DC_MACHINE "clausing-1301" CACHE STRING "Machine profile to build for (a file name in machines/, without .json)")
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/machines/${DC_MACHINE}.json")
  message(FATAL_ERROR "DC_MACHINE is '${DC_MACHINE}', but there is no machines/${DC_MACHINE}.json")
endif()

file(STRINGS "${CMAKE_SOURCE_DIR}/VERSION" DC_VERSION LIMIT_COUNT 1)

set(DC_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes
                -Wformat=2 -Wundef -Werror)
if(DC_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- Core logic: portable C, no hardware, no screen ----
add_library(dc_core STATIC
  core/src/dc_app.c
  core/src/dc_controls.c
  core/src/dc_gearbox.c
  core/src/dc_hold.c
  core/src/dc_knob.c
  core/src/dc_machine.c
  core/src/dc_machines_data.c
  core/src/dc_panel.c
  core/src/dc_settings.c
  core/src/dc_spindle.c
  core/src/dc_tach.c
  core/src/dc_wifi.c)
target_include_directories(dc_core PUBLIC core/include)
target_compile_options(dc_core PRIVATE ${DC_WARNINGS})
target_compile_definitions(dc_core PUBLIC DC_VERSION="${DC_VERSION}")

# ---- Tests ----
enable_testing()
foreach(t tach spindle controls panel knob hold machine gearbox settings wifi app)
  add_executable(test_${t} tests/test_${t}.c)
  target_link_libraries(test_${t} PRIVATE dc_core)
  target_compile_options(test_${t} PRIVATE -Wall -Wextra -Werror)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# The machine profiles in machines/ and the table built from them. These need
# Python 3; without it the C tests above still run.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME machine_profiles
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/machines.py build --check)
  add_test(NAME machine_tool
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_machines_tool.py)
else()
  message(STATUS "Python 3 not found: the machine profile checks will not run")
endif()

# ---- Screen simulator ----
if(DC_BUILD_SIM)
  add_subdirectory(sim)
endif()
