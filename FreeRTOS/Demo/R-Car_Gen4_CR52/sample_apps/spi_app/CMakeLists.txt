#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#

set(app_name "spi_app")

add_executable(${app_name}
    main.c
)

target_link_libraries(${app_name}
    freertos_bsp m c
)

target_link_options(${app_name}
    PUBLIC
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${app_name}.map
)

convert_bin_to_srec(${app_name})
