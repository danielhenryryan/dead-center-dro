# Dead Center firmware, for the Waveshare ESP32-P4-WIFI6-Touch-LCD-7B.
# Built with ESP-IDF, not with the CMakeLists.txt at the top of the repository.
cmake_minimum_required(VERSION 3.16)

# One version number for the simulator and the firmware.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../VERSION" PROJECT_VER LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_LIST_DIR}/../VERSION")

# Build only what main needs.
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(dead-center)
