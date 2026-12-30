#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#

set(app_name "ethercat_kickcat_timing")

# Prefix of every UART line, used to pick this image's output out of the log.
set(ETHERCAT_KICKCAT_MARKER "a9bc84f2538ba1caca00a537290cd136" CACHE STRING "32 hex marker printed by ${app_name}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/marker.h "#define KC_MARKER \"${ETHERCAT_KICKCAT_MARKER}\"\n")

add_executable(${app_name}
    main.c
    ${app_name}.cc
)

target_compile_options(${app_name}
    PRIVATE
        ${ETHERCAT_KICKCAT_OPT}
)

target_compile_definitions(${app_name}
    PRIVATE
        MARKER_H="${CMAKE_CURRENT_BINARY_DIR}/marker.h"
)

target_link_libraries(${app_name}
    ethercat_kickcat freertos_bsp stdc++ supc++ m c
)

target_link_options(${app_name}
    PUBLIC
        # No --specs=nano.specs: libstdc++_nano has no unwind tables, so every C++ throw ends in std::terminate.
        -Wl,--gc-sections
        # Logs every C++ throw on the UART before unwinding (see __wrap___cxa_throw).
        -Wl,--wrap=__cxa_throw
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${app_name}.map
)

convert_bin_to_srec(${app_name})
