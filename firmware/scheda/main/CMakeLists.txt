idf_component_register(SRCS "main.cpp" "schermo.cpp" "audio.cpp" "corpo.cpp" "rete.cpp" "ascolto.cpp" "memoria.cpp" "luci.cpp" "../../k3.cpp"
  INCLUDE_DIRS "." "../.."
  REQUIRES driver esp_lcd esp_wifi esp_event esp_netif nvs_flash esp_http_client esp_https_ota esp_http_server app_update mbedtls esp_timer esp_psram json lwip)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++20 -Wno-missing-field-initializers -Wno-format-truncation -Wno-unused-function -Wno-misleading-indentation -Wno-error)
set_source_files_properties("../../k3.cpp" PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math;-w")
if(DEFINED ENV{K3_PROVA})
  target_compile_definitions(${COMPONENT_LIB} PRIVATE K3_PROVA=1)
endif()
