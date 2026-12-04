idf_component_register(
  SRCS "main.cpp"
       "io.cpp"
       "settings.cpp"
       "app_events.cpp"
       "logic/seed_monitor.cpp"
       "logic/seed_sim.cpp"
       "logic/speed_select.cpp"
       "ui/texts.cpp"
       "ui/vt_screen.cpp"
       "isobus/isobus_app.cpp"
       "isobus/tc_link.cpp"
       "isobus/dm1.cpp"
       "isobus/speed_source.cpp"
  INCLUDE_DIRS "."
  REQUIRES agisostack driver esp_driver_uart nvs_flash esp_timer esp_adc esp_hw_support esp_app_format
  EMBED_FILES "pool/object_pool_bg_6.iop" "pool/object_pool_bg_8.iop" "pool/object_pool_bg_12.iop"
              "pool/object_pool_bg_16.iop" "pool/object_pool_bg_24.iop"
              "pool/object_pool_en_6.iop" "pool/object_pool_en_8.iop" "pool/object_pool_en_12.iop"
              "pool/object_pool_en_16.iop" "pool/object_pool_en_24.iop")

target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
