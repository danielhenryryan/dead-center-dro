# The logic in core/, built as it is for the simulator and with the same
# warnings. Nothing here adds to it.
set(core_dir "${CMAKE_CURRENT_LIST_DIR}/../../../core")
idf_component_register(SRC_DIRS "${core_dir}/src"
                       INCLUDE_DIRS "${core_dir}/include")

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../../../VERSION" dc_version LIMIT_COUNT 1)
target_compile_definitions(${COMPONENT_LIB} PUBLIC DC_VERSION="${dc_version}")
target_compile_options(${COMPONENT_LIB} PRIVATE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wformat=2 -Wundef -Werror)
set_target_properties(${COMPONENT_LIB} PROPERTIES C_STANDARD 11 C_EXTENSIONS OFF)
