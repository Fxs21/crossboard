idf_component_register(SRCS "main.c"
                            "hal_clock.c"
                            "hal_display.c"
                            "hal_gps.c"
                            "hal_power.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES bsp xtrack
                    WHOLE_ARCHIVE)
