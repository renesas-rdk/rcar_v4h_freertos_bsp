#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#
# Two RPMsg samples on the BSP VirtIO driver (drivers/virtio), both talking to
# it only through the R_VIRTIO_* API from include/virtio/r_virtio.h:
#
#   virtio_rpmsg_echo CR52 back end <-> Linux front end.  Every frame Linux sends
#                     is printed on the CR52 console and returned byte for byte.
#
#   virtio_rpmsg      CR52 front end <-> CR52 back end, both on this core.  No
#                     Linux peer needed, so it validates the memory map and the
#                     driver before the Cortex-A side is up.
#
# Notification is shared-memory polling only. MFIS is never initialised:
# virtio_rpmsg_echo overrides R_VIRTIO_UseMfis() to return 0 and virtio_rpmsg relies
# on the weak default in r_virtio.c, which also returns 0. MFIS would not work
# for virtio_rpmsg in any case, since it only signals CR -> CA, never CR -> CR.
#
# Both share lscript_rsc_table_virtio.ld, which reserves one 1 MiB slice per
# channel at 0x96600000 / 0x96700000 / 0x96800000.
#

if(NOT ENABLE_OPENAMP)
    message(FATAL_ERROR "virtio_rpmsg requires -DENABLE_OPENAMP=1")
endif()

# Channel -> resource-table slice. Override with -DRPMSG_MFIS_CH=<0|1|2>.
if(NOT DEFINED RPMSG_MFIS_CH)
    set(RPMSG_MFIS_CH 0)
endif()

if(NOT RPMSG_MFIS_CH MATCHES "^[012]$")
    message(FATAL_ERROR
        "RPMSG_MFIS_CH=${RPMSG_MFIS_CH}: only channels 0, 1 and 2 have a "
        "resource-table slice reserved in lscript_common.ld")
endif()

# Set to 1 to print the BSP VirtIO driver start-up trace.
if(NOT DEFINED RPMSG_TRACE)
    set(RPMSG_TRACE 0)
endif()

message(STATUS "virtio_rpmsg: channel ${RPMSG_MFIS_CH}, "
               "polling mode, trace ${RPMSG_TRACE}")

#
# add_virtio_target - declare one sample target
#   target  executable name
#   source  sample entry source file
#
macro(add_virtio_target target source)
    add_executable(${target}
        ${source}
    )

    target_compile_definitions(${target}
        PRIVATE
        RPMSG_APP_MFIS_CH=${RPMSG_MFIS_CH}
        RPMSG_APP_TRACE=${RPMSG_TRACE}
    )

    target_link_libraries(${target}
        freertos_bsp
        openamp
        libmetal
        m
    )

    target_link_options(${target}
        PRIVATE
        -T${BSP_DIR}/common/linker/lscript_rsc_table_virtio.ld
    )

    # Add output program address map file
    target_link_options(${target} BEFORE
        PRIVATE
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${target}.map
    )

    convert_bin_to_srec(${target})
endmacro()

add_virtio_target(virtio_rpmsg_echo   virtio_rpmsg_echo.c)
add_virtio_target(virtio_rpmsg virtio_rpmsg.c)
