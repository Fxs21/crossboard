idf_component_register(SRCS "main.c"
                            "hal_backlight.c"
                            "hal_clock.c"
                            "hal_display.c"
                            "hal_gps.c"
                            "hal_imu.c"
                            "hal_mag.c"
                            "hal_map.c"
                            "hal_power.c"
                            "hal_storage.c"
                            "hal_thread.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES bsp xtrack esp_timer
                    WHOLE_ARCHIVE)
