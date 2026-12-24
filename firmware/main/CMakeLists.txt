idf_component_register(
  SRCS app_main.cpp board.cpp ble_radio.cpp wifi_updater.cpp
  INCLUDE_DIRS .
  PRIV_REQUIRES core bt nvs_flash app_update bootloader_support esp_wifi esp_netif esp_event esp_http_server
                esp_http_client esp_partition esp_adc esp_driver_spi esp_driver_ledc esp_driver_gpio esp_timer
                esp_hw_support esp_app_format)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
