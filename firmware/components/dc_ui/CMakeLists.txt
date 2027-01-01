# The screens in ui/, built as they are for the simulator.
set(ui_dir "${CMAKE_CURRENT_LIST_DIR}/../../../ui")
idf_component_register(SRC_DIRS "${ui_dir}" "${ui_dir}/fonts" "${ui_dir}/images"
                       INCLUDE_DIRS "${ui_dir}"
                       REQUIRES dc_core lvgl)

# The generated logo file then includes "lvgl.h", as it does in the simulator.
target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
