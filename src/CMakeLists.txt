set(HP_EXTRA_SOURCES "")
if(PRINTSERVER_PROFILE STREQUAL "hp" OR PRINTSERVER_PROFILE STREQUAL "hp_p1008" OR PRINTSERVER_PROFILE STREQUAL "all")
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/hp_p1006.dl")
        execute_process(COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/../tools/prepare_hp_firmware.py"
                        --out "${CMAKE_CURRENT_LIST_DIR}/hp_p1006.dl"
                        RESULT_VARIABLE HP_PREPARE_RESULT)
        if(HP_PREPARE_RESULT EQUAL 0 AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/hp_p1006_blob.c")
            list(APPEND HP_EXTRA_SOURCES "hp_p1006_blob.c")
            add_compile_definitions(PRINTSERVER_HP_EMBEDDED_BLOB=1)
        endif()
    else()
        message(STATUS "No local src/hp_p1006.dl: building clean open-source HP firmware (upload .dl once at /hp-firmware)")
    endif()
endif()
list(APPEND HP_EXTRA_SOURCES "hp_raw_bridge.c")
idf_component_register(SRCS "main.c" "status_led.c" "usb_printer.c" "hp_firmware.c" "print_job.c" "wifi.c" "setup_portal.c" "cloud_update.c" "network_settings.c" "wol.c" "wol_settings.c" "telegram_bot.c" "airprint_esp.c" "debug.c" "symtab.c" "oled.c" "qemu_selftest.c" ${HP_EXTRA_SOURCES}
                       INCLUDE_DIRS "."
                       REQUIRES wol_core lwip portal_dns esp_http_client mbedtls hp_bootstrap network_config json improv_serial esp_driver_uart usb canon_bjl airprint printers scanner webui oled esp_driver_rmt esp_driver_gpio esp_driver_i2c esp_timer esp_wifi
                                esp_netif esp_eth nvs_flash mdns
                                esp_http_server app_update espcoredump esp_partition bootloader_support)
