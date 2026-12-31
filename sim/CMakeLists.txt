# The screen simulator: the real interface code drawn by LVGL in a desktop
# window (needs SDL2), or straight to picture files with no window at all.
include(FetchContent)

# LVGL uses a few POSIX functions, so this folder builds as GNU C. The core
# logic stays strict C11.
set(CMAKE_C_EXTENSIONS ON)

set(LV_BUILD_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "" FORCE)
set(LV_BUILD_LVGL_H_SIMPLE_INCLUDE ON CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)

# LVGL is pinned to an exact release and checked against its checksum, so the
# build can't silently pick up different code.
FetchContent_Declare(lvgl
  URL https://github.com/lvgl/lvgl/archive/refs/tags/v9.4.0.tar.gz
  URL_HASH SHA256=932c864de98431b38c5758a87f1de12bbee7b76943b8312bcf13d2f29ac14627
  DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
FetchContent_MakeAvailable(lvgl)

find_package(SDL2 QUIET)

file(GLOB DC_UI_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/ui/*.c"
  "${CMAKE_SOURCE_DIR}/ui/fonts/*.c"
  "${CMAKE_SOURCE_DIR}/ui/images/*.c")

add_executable(dead-center-sim main.c ${DC_UI_SOURCES})
target_include_directories(dead-center-sim PRIVATE "${CMAKE_SOURCE_DIR}/ui")
target_compile_definitions(dead-center-sim PRIVATE DC_MACHINE="${DC_MACHINE}")
target_link_libraries(dead-center-sim PRIVATE dc_core lvgl m)
set_source_files_properties(main.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")

if(SDL2_FOUND)
  message(STATUS "Simulator: SDL2 found, building with a window")
  target_compile_definitions(lvgl PUBLIC LV_USE_SDL=1)
  if(TARGET SDL2::SDL2)
    target_link_libraries(lvgl PUBLIC SDL2::SDL2)
  else()
    target_include_directories(lvgl PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(lvgl PUBLIC ${SDL2_LIBRARIES})
  endif()
else()
  message(STATUS "Simulator: SDL2 not found, building for picture output only (--shots)")
endif()
