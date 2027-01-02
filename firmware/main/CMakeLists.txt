idf_component_register(SRCS "main.c" "controls.c" "storage.c" "wifi.c"
                       PRIV_REQUIRES dc_core dc_ui esp_app_format esp_driver_gpio esp_driver_pcnt esp_event esp_hw_support esp_netif esp_psram esp_system esp_timer esp_wifi nvs_flash)

# The machine this unit is for: the id of a profile in machines/. For another
# one, build with: idf.py -DDC_MACHINE=example-mill build
if(NOT DC_MACHINE)
  set(DC_MACHINE "clausing-1301")
endif()
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../machines/${DC_MACHINE}.json")
  message(FATAL_ERROR "DC_MACHINE is '${DC_MACHINE}', but there is no machines/${DC_MACHINE}.json")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE DC_MACHINE="${DC_MACHINE}")
