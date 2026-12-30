#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#
# OpenAMP reference RPMsg samples, kept as close to the upstream open-amp
# apps/ layout as possible: the app carries its own platform/remoteproc port
# (platform_rcar.c, remoteproc_rcar.c, rsc_table.c) instead of using the BSP
# VirtIO driver in drivers/virtio.  See sample_apps/virtio_rpmsg for the
# variant built on that driver.
#
# One executable per MFIS channel, because the resource table is placed by a
# per-channel linker script:
#
#   MFIS_CHAN 0 -> lscript_rsc_table_vram1.ld -> slice 0x96600000
#   MFIS_CHAN 1 -> lscript_rsc_table_vram2.ld -> slice 0x96700000
#

if(NOT ENABLE_OPENAMP)
    message(FATAL_ERROR "rpmsg_sample requires -DENABLE_OPENAMP=1")
endif()

# Per-channel shared-memory slice, matching device_memory_map.h:
#   slice_base = 0x96600000 + channel * CH_SLICE_SIZE(0x100000)
#   vring 0    = slice_base + VRING_TX_OFFSET(0x10000)
#   vring 1    = slice_base + VRING_RX_OFFSET(0x20000)
#
# upstream rsc_table.c already honours -DRING_TX / -DRING_RX and only falls
# back to FW_RSC_U32_ADDR_ANY when they are absent.  ADDR_ANY expects the Linux
# host to allocate the vrings and write the addresses back, which cannot happen
# here: the CR52 boots independently, so nothing patches the table and
# remoteproc_get_io_with_da() fails on the device side.
function(rpmsg_sample_ring_addrs channel out_tx out_rx)
    math(EXPR _base "0x96600000 + ${channel} * 0x100000" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR _tx   "${_base} + 0x10000"                 OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR _rx   "${_base} + 0x20000"                 OUTPUT_FORMAT HEXADECIMAL)
    set(${out_tx} ${_tx} PARENT_SCOPE)
    set(${out_rx} ${_rx} PARENT_SCOPE)
endfunction()

macro(add_rpmsg_app APP_NAME SOURCE_FILE MFIS_CHAN VRAM_REGION)
    rpmsg_sample_ring_addrs(${MFIS_CHAN} _ring_tx _ring_rx)

    add_executable(${APP_NAME}
        ${SOURCE_FILE}
        platform_rcar.c
        remoteproc_rcar.c
        rsc_table.c
    )
    target_compile_definitions(${APP_NAME}
        PUBLIC
        MFIS_CHAN=${MFIS_CHAN}
        RING_TX=${_ring_tx}
        RING_RX=${_ring_rx}
    )
    target_include_directories(${APP_NAME}
        PRIVATE
        ${BSP_DIR}
        ${BSP_DIR}/CMSIS_5
        ${BSP_DIR}/CMSIS_5/CMSIS/Core_R/Include
    )
    target_link_libraries(${APP_NAME}
        freertos_bsp
        openamp
        libmetal
        m
    )
    target_link_options(${APP_NAME}
        PRIVATE
        -T${BSP_DIR}/common/linker/lscript_rsc_table_vram${VRAM_REGION}.ld
    )
    target_link_options(${APP_NAME} BEFORE
        PRIVATE
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${APP_NAME}.map
    )
    convert_bin_to_srec(${APP_NAME})

    message(STATUS "rpmsg_sample: ${APP_NAME} ch=${MFIS_CHAN} "
                   "vring0=${_ring_tx} vring1=${_ring_rx}")
endmacro()

if(NOT DEFINED MFIS_CHAN)
    set(CORES 0 1)
    foreach(CORE IN LISTS CORES)
        if(CORE EQUAL 0)
            set(VRAM_REGION 1)
            set(MFIS_CHAN 0)
        elseif(CORE EQUAL 1)
            set(VRAM_REGION 2)
            set(MFIS_CHAN 1)
        else()
            message(FATAL_ERROR "INVALID CORE: ${CORE}")
        endif()

        add_rpmsg_app(
            "rpmsg_mfis${MFIS_CHAN}_cluster0_core${CORE}"
            "rpmsg-echo.c"
            ${MFIS_CHAN}
            ${VRAM_REGION}
        )
        add_rpmsg_app(
            "rpmsg_perf_mfis${MFIS_CHAN}_cluster0_core${CORE}"
            "rpmsg-perf.c"
            ${MFIS_CHAN}
            ${VRAM_REGION}
        )
    endforeach()
else()
    if(NOT MFIS_CHAN EQUAL 0 AND NOT MFIS_CHAN EQUAL 1 AND NOT MFIS_CHAN EQUAL 2)
        message(FATAL_ERROR
            "MFIS CHANNEL ${MFIS_CHAN}: RPMSG NOT supported! Re-check with Linux team!")
    endif()
    message(STATUS "USER define: MFIS channel ${MFIS_CHAN}")

    if(RAM_REGION EQUAL 1)
        set(CORE 0)
    elseif(RAM_REGION EQUAL 2)
        set(CORE 1)
    else()
        set(CORE 0)
    endif()

    add_rpmsg_app(
        "rpmsg_mfis${MFIS_CHAN}_cluster0_core${CORE}"
        "rpmsg-echo.c"
        ${MFIS_CHAN}
        ${RAM_REGION}
    )
    add_rpmsg_app(
        "rpmsg_perf_mfis${MFIS_CHAN}_cluster0_core${CORE}"
        "rpmsg-perf.c"
        ${MFIS_CHAN}
        ${RAM_REGION}
    )
endif()

add_rpmsg_app("rpmsg_multi_task" "rpmsg_multi_task.c" 0 1)

# The four rpmsg_echo_aiacc* targets were dropped: they ask for
# lscript_rsc_table_aiacc{0_0,0_1,1_0,1_1}.ld, none of which exist in
# common/linker/, and they target AI-ACC cores rather than this CR52.
# rpmsg_echo_aiacc.c is kept for reference but is not built.
