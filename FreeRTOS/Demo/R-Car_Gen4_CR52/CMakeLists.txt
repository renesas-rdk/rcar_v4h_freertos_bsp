#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#

cmake_minimum_required(VERSION 3.31.0)

project(rcar-freertos-bsp VERSION 1.0.0)

enable_language(C ASM)

file(REAL_PATH ${CMAKE_SOURCE_DIR}/../../.. FREERTOS_DIR)
set(BSP_DIR ${CMAKE_SOURCE_DIR})
set(KERNEL_DIR ${FREERTOS_DIR}/FreeRTOS/Source)
set(LOGGING_DIR ${FREERTOS_DIR}/FreeRTOS-Plus/Source/Utilities/logging)
set(LINKER_DIR ${BSP_DIR}/common/linker)

message(STATUS ${BSP_DIR})
message(STATUS ${KERNEL_DIR})
message(STATUS ${LOGGING_DIR})

# Platform
set(BSP_PLATFORM "RCAR_GEN4" CACHE STRING "Select platform device")
string(TOUPPER "${BSP_PLATFORM}" BSP_PLATFORM_UC)
if(NOT BSP_PLATFORM_UC STREQUAL "RCAR_GEN4")
    message(FATAL_ERROR "Unsupported BSP_PLATFORM = '${BSP_PLATFORM}'. Allowed: RCAR_GEN4")
endif()

message(STATUS "Build for platform: ${BSP_PLATFORM_UC}")
add_compile_definitions(${BSP_PLATFORM_UC}_PLATFORM)
add_compile_definitions(BSP_PLATFORM=${BSP_PLATFORM_UC}_PLATFORM)

# Device
set(BSP_RCAR_DEVICE "V4H" CACHE STRING "Select R-Car device")
string(TOUPPER "${BSP_RCAR_DEVICE}"     BSP_RCAR_DEVICE_UC)
string(TOLOWER "${BSP_RCAR_DEVICE}"     BSP_RCAR_DEVICE_LC)
if(NOT BSP_RCAR_DEVICE_UC STREQUAL "V4H")
    message(FATAL_ERROR "Unsupported BSP_RCAR_DEVICE = '${BSP_RCAR_DEVICE}'. Allowed: V4H")
endif()

message(STATUS "R-Car device: ${BSP_RCAR_DEVICE_UC}")
add_compile_definitions(RCAR_${BSP_RCAR_DEVICE_UC})
add_compile_definitions(BSP_RCAR_DEVICE=RCAR_${BSP_RCAR_DEVICE_UC})

# Board
set(BSP_BOARD "v4h_sparrowhawk" CACHE STRING "Select R-Car Evaluation board")
string(TOUPPER "${BSP_BOARD}"           BSP_BOARD_UC)
string(TOLOWER "${BSP_BOARD}"           BSP_BOARD_LC)
if((NOT BSP_BOARD_LC STREQUAL "v4h_sparrowhawk") AND (NOT BSP_BOARD_LC STREQUAL "v4h_whitehawk"))
    message(FATAL_ERROR "Unsupported BSP_BOARD = '${BSP_BOARD}'. Allowed: V4H_SparrowHawk, V4H_WhiteHawk")
endif()

message(STATUS "Board: ${BSP_BOARD_UC}")
add_compile_definitions(${BSP_BOARD_UC})
add_compile_definitions(BSP_BOARD=${BSP_BOARD_UC})

# Execution RAM
set(RAM_REGION 1 CACHE STRING "Select execution RAM for FreeRTOS")
if((NOT RAM_REGION EQUAL 0) AND (NOT RAM_REGION EQUAL 1))
    message(FATAL_ERROR "Unsupported RAM_REGION = '${RAM_REGION}'. Allowed: 0 or 1")
endif()

if(RAM_REGION EQUAL 0)
    message(STATUS "Your application will be run on R-Car RT-VRAM1. CAUTION: Ensure that R-Car's bootloader or IPL MUST setup Extended Mode for RT-VRAM1 before using this memory area!")
    set(LDFILE ${BSP_DIR}/common/linker/lscript_rt-vram1.ld)     
else()
    message(STATUS "Your application will be run on R-Car DRAM")
    set(LDFILE ${BSP_DIR}/common/linker/lscript_dram.ld)
endif()

# Real time serial log baudrate
if(BSP_BOARD_LC STREQUAL "v4h_whitehawk")
    set(BSP_SERIAL_LOG_BAUDRATE 921600 CACHE STRING "UART baudrate for FreeRTOS log print function")
else()
    set(BSP_SERIAL_LOG_BAUDRATE 115200 CACHE STRING "UART baudrate for FreeRTOS log print function")
endif()

set(BSP_SERIAL_LOG_BAUDRATE_ALLOWED 9600 19200 38400 57600 115200 230400 460800 921600)
if(NOT BSP_SERIAL_LOG_BAUDRATE IN_LIST BSP_SERIAL_LOG_BAUDRATE_ALLOWED)
    message(FATAL_ERROR
        "Unsupported BSP_SERIAL_LOG_BAUDRATE = '${BSP_SERIAL_LOG_BAUDRATE}'. Allowed: ${BSP_SERIAL_LOG_BAUDRATE_ALLOWED}")
endif()

message(STATUS "UART baudrate for FreeRTOS log print function: ${BSP_SERIAL_LOG_BAUDRATE}")
add_compile_definitions(SERIAL_LOG_BAUDRATE=${BSP_SERIAL_LOG_BAUDRATE})

# Startup delay before FreeRTOS initialises anything (e.g. let Linux finish booting first)
set(BSP_STARTUP_DELAY_MS 0 CACHE STRING "Delay in ms at the start of SystemInit(), 0 = no delay")
if(NOT BSP_STARTUP_DELAY_MS MATCHES "^[0-9]+$" OR BSP_STARTUP_DELAY_MS GREATER 300000)
    message(FATAL_ERROR "Unsupported BSP_STARTUP_DELAY_MS = '${BSP_STARTUP_DELAY_MS}'. Allowed: 0..300000 (ms)")
endif()
if(NOT BSP_STARTUP_DELAY_MS EQUAL 0)
    message(STATUS "FreeRTOS application will be delayed ${BSP_STARTUP_DELAY_MS} ms before startup")
endif()
add_compile_definitions(BSP_STARTUP_DELAY_MS=${BSP_STARTUP_DELAY_MS}U)

### Set common build flags
set(CACHE_ENABLE 1 CACHE STRING "Enable cache for CPU CR52")
if((NOT CACHE_ENABLE EQUAL 0) AND (NOT CACHE_ENABLE EQUAL 1))
    message(FATAL_ERROR "Unsupported CACHE_ENABLE = '${CACHE_ENABLE}'. Allowed: 0 or 1")
endif()
message(STATUS "CACHE option: ${CACHE_ENABLE}")

set(TCM_ENABLE 1 CACHE STRING "Enable TCM for CPU CR52")
if((NOT TCM_ENABLE EQUAL 0) AND (NOT TCM_ENABLE EQUAL 1))
    message(FATAL_ERROR "Unsupported TCM_ENABLE = '${TCM_ENABLE}'. Allowed: 0 or 1")
endif()
message(STATUS "TCM option: ${TCM_ENABLE}")

set(CMAKE_ASM_FLAGS "--specs=nosys.specs")
set(CMAKE_C_FLAGS "-std=c99")

# =======================================
# FPU / VFP configuration (per platform)
# =======================================
if(BSP_PLATFORM_UC STREQUAL "RCAR_GEN4")
    set(CONFIG_FPU          ON)
    set(CONFIG_CPU_HAS_VFP  ON)
    set(FPU_TYPE   "neon-fp-armv8")
    set(FLOAT_ABI  "hard")
else()
    set(CONFIG_FPU          OFF)
    set(CONFIG_CPU_HAS_VFP  OFF)
    set(FPU_TYPE   "none")
    set(FLOAT_ABI  "soft")
endif()

message(STATUS "FPU: CONFIG_FPU=${CONFIG_FPU}, float-abi=${FLOAT_ABI}, fpu=${FPU_TYPE}")

if(CONFIG_FPU AND CONFIG_CPU_HAS_VFP)
    add_compile_definitions(CONFIG_FPU CONFIG_CPU_HAS_VFP)
    add_compile_options(-mfpu=${FPU_TYPE} -mfloat-abi=${FLOAT_ABI})
else()
    add_compile_options(-mfloat-abi=soft)
endif()

add_compile_options(
    # C/ASM only: g++ cannot undo -ffreestanding, and C++ code (KickCAT) needs the hosted library.
    $<$<COMPILE_LANGUAGE:C,ASM>:-ffreestanding>
    -mcpu=cortex-r52 -mtune=cortex-r52
    -Wno-unknown-pragmas -DSCMI_DEBUG -DRAM_REGION=${RAM_REGION} -g -O0
    -DCACHE_ENABLE=${CACHE_ENABLE}
    -DTCM_ENABLE=${TCM_ENABLE}
    ${global_definition}
    #-ffile-prefix-map=${FREERTOS_DIR}/=
)

add_link_options(
    -mcpu=cortex-r52 -mfpu=${FPU_TYPE} -mfloat-abi=${FLOAT_ABI}
    -lnosys --specs=nosys.specs
    -L${BSP_DIR}/common/linker/ -T ${LDFILE} -Wl,--no-warn-rwx-segments
)

#######################################################################################
### Set the common BSP and upstream projects source files
set(kernel_source
    ${KERNEL_DIR}/croutine.c
    ${KERNEL_DIR}/event_groups.c
    ${KERNEL_DIR}/list.c
    ${KERNEL_DIR}/queue.c
    ${KERNEL_DIR}/stream_buffer.c
    ${KERNEL_DIR}/tasks.c
    ${KERNEL_DIR}/timers.c
)

file(GLOB SCMI_SRC_LIST
    ${BSP_DIR}/drivers/firmware/scmi/src/*.c
    )

set(MFIS_SRC
    ${BSP_DIR}/drivers/mfis/mfis.c
)

set(STATE_MANAGER_SRC
        ${BSP_DIR}/drivers/state-manager/state_manager.c
    )

file(GLOB AUDIO_SRC_LIST
    ${BSP_DIR}/drivers/audio/ak4619_module.c
    ${BSP_DIR}/drivers/audio/adg.c
    ${BSP_DIR}/drivers/audio/ssi.c
    ${BSP_DIR}/drivers/audio/rcar_audio_api.c
    ${BSP_DIR}/drivers/audio/rcar_audio.c
)

set(bsp_source
    ${BSP_DIR}/common/boot.S
    ${BSP_DIR}/common/asm_vectors.S
    ${BSP_DIR}/common/FreeRTOS_tick_config.c
    ${BSP_DIR}/common/startup.c
    ${BSP_DIR}/common/interrupts.c
    ${BSP_DIR}/common/heap_useNewlib.c
    ${BSP_DIR}/common/idle_task.c
    ${BSP_DIR}/CMSIS_5/irq_ctrl_gic.c
    ${BSP_DIR}/drivers/gic/gic.c
    ${BSP_DIR}/drivers/smmu/smmu.c
    ${BSP_DIR}/drivers/smmu/translation_table.c
    ${BSP_DIR}/drivers/module_controller/module_controller.c
    ${BSP_DIR}/drivers/serial/serial.c
    ${BSP_DIR}/drivers/serial/scif.c
    ${BSP_DIR}/drivers/mpu/mpu.c
    ${BSP_DIR}/drivers/tcm/tcm.c
    ${BSP_DIR}/drivers/gpio/r_gpio_api.c
    ${BSP_DIR}/drivers/gpio/r_gpio.c
    ${BSP_DIR}/drivers/pfc/r_pfc_api.c
    ${BSP_DIR}/drivers/dmac/dmac.c
    ${BSP_DIR}/drivers/i2c/r_i2c.c
    ${BSP_DIR}/drivers/spi/r_msiof.c
    ${BSP_DIR}/drivers/spi/r_spi.c
    ${BSP_DIR}/drivers/can/r_canfd.c
    ${BSP_DIR}/drivers/watchdog/r_swdt.c
    ${BSP_DIR}/drivers/watchdog/r_wwdt.c
    ${BSP_DIR}/drivers/watchdog/r_wwdt_reg.c
    ${BSP_DIR}/common/ARM_CR52/port.c
    ${BSP_DIR}/common/rcar_utils.c
    ${BSP_DIR}/boards/${BSP_BOARD_LC}/board_cfg.c
    ${BSP_DIR}/drivers/pwm/r_pwm.c

    ${MFIS_SRC}
    ${SCMI_SRC_LIST}
    ${STATE_MANAGER_SRC}
    ${BSP_DIR}/drivers/wcrc/r_wcrc.c
    # ${BSP_DIR}/drivers/wcrc/r_crc_wrapper.c  # TODO: port to R_DMAC_Open/Transfer/Close

    ${AUDIO_SRC_LIST}
    # ${BSP_DIR}/drivers/taud/r_taud.c
    # ${BSP_DIR}/drivers/taud/r_taud_reg.c
    # ${BSP_DIR}/drivers/taud/r_taud_api.c
    # ${BSP_DIR}/drivers/ecm/r_ecm.c
)

if(ENABLE_OPENAMP)
    list(APPEND bsp_source
        ${BSP_DIR}/common/libmetal/metal/cpu.c
        ${BSP_DIR}/drivers/virtio/platform_rcar.c
        ${BSP_DIR}/drivers/virtio/remoteproc_rcar.c
        ${BSP_DIR}/drivers/virtio/rsc_table.c
        ${BSP_DIR}/drivers/virtio/r_virtio.c
        ${BSP_DIR}/drivers/virtio-iommu-backend/r_virtio_iommu_backend.c
        ${BSP_DIR}/drivers/virtio-iommu-frontend/r_virtio_iommu_frontend.c
    )
endif()

if(ENABLE_ETHERCAT_KICKCAT)
    enable_language(CXX)
    # Optimization for the EtherCAT targets only (AVB0 driver, KickCAT library, EtherCAT samples);
    # it comes after the global -O0, so it wins. -O2 makes the cyclic exchange about 3.5x faster.
    set(ETHERCAT_KICKCAT_OPT "-O2" CACHE STRING "Optimization flag for the EtherCAT KickCAT targets")
    list(APPEND bsp_source
        ${BSP_DIR}/drivers/ethercat_kickcat/ethercat_kickcat_mac.c
    )
    set_source_files_properties(${BSP_DIR}/drivers/ethercat_kickcat/ethercat_kickcat_mac.c
        PROPERTIES COMPILE_OPTIONS "${ETHERCAT_KICKCAT_OPT}"
    )
endif()

add_library(dummy OBJECT
    ${BSP_DIR}/common/dummy.c
)
link_libraries(dummy)

add_library(freertos_bsp STATIC
    ${kernel_source}
    ${bsp_source}
)

target_include_directories(freertos_bsp
    PUBLIC
        $<BUILD_INTERFACE:${KERNEL_DIR}/include>
        $<BUILD_INTERFACE:${BSP_DIR}/include>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/mpu>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/module_controller>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/serial>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/timer>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/gic>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/mfis>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/pfc>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/gpio>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/audio>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/i2c>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/spi>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/dmac>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/watchdog>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/iommu>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/firmware>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/smmu>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/wcrc>
        # $<BUILD_INTERFACE:${BSP_DIR}/drivers/taud>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/ecm>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/tcm>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/pwm>
        # LOGGING
        $<BUILD_INTERFACE:${LOGGING_DIR}>
        # COMMON
        $<BUILD_INTERFACE:${BSP_DIR}/common/include>
        $<BUILD_INTERFACE:${BSP_DIR}/common/include/${BSP_RCAR_DEVICE_LC}>
        
        $<BUILD_INTERFACE:${BSP_DIR}/boards/${BSP_BOARD_LC}/include>

        $<INSTALL_INTERFACE:include/kernel/include>
        $<INSTALL_INTERFACE:include>
        
    PRIVATE 
        $<BUILD_INTERFACE:${BSP_DIR}>
        $<BUILD_INTERFACE:${BSP_DIR}/CMSIS_5>
        $<BUILD_INTERFACE:${BSP_DIR}/CMSIS_5/CMSIS/Core_R/Include>
)

if(ENABLE_OPENAMP)
    target_include_directories(freertos_bsp PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/libraries/openamp/open-amp/lib/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/libraries/libmetal/build/lib/include>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/virtio>
        $<BUILD_INTERFACE:${BSP_DIR}/drivers/virtio-iommu-backend>
    )
endif()

### Installation config
# Kernel
install(
    DIRECTORY ${KERNEL_DIR}/include
    DESTINATION include/kernel
    FILES_MATCHING PATTERN "*.h"
)
# BSP
install(
    TARGETS freertos_bsp dummy
    EXPORT freertos_bspTargets
    ARCHIVE DESTINATION lib
    OBJECTS DESTINATION .
)
install(
    EXPORT freertos_bspTargets
    NAMESPACE freertos_bsp::
    DESTINATION lib
)
install(
    FILES ${CMAKE_SOURCE_DIR}/freertos_bspConfig.cmake
    DESTINATION .
)
install(
    DIRECTORY ${BSP_DIR}/include
    DESTINATION .
)
# Specify device tree header depend on BSP_BOARD
install(
    FILES ${BSP_DIR}/boards/${BSP_BOARD_LC}/include/device_tree.h
    DESTINATION include
)

# Specify interrupt id header depend on BSP_RCAR_DEVICE
install(
    FILES ${BSP_DIR}/common/include/${BSP_RCAR_DEVICE_LC}/interrupt_id.h
    DESTINATION include
)

# Specify pd/clk/reset id header depend on BSP_RCAR_DEVICE
install(
    DIRECTORY ${BSP_DIR}/common/include/${BSP_RCAR_DEVICE_LC}/state-manager/
    DESTINATION include/state-manager
    FILES_MATCHING
        PATTERN "*.h"
)

# Logging
install(
    FILES
        ${LOGGING_DIR}/logging.h
        ${LOGGING_DIR}/logging_levels.h
        ${LOGGING_DIR}/logging_stack.h
    DESTINATION include
)

# Linker scripts
install(
    DIRECTORY ${BSP_DIR}/common/linker
    DESTINATION .
    FILES_MATCHING PATTERN "*.ld"
)

install(
    DIRECTORY ${CMAKE_BINARY_DIR}/sample_apps/
    DESTINATION bins
    FILES_MATCHING
        PATTERN "*.elf"
        PATTERN "*.bin"
        PATTERN "*.srec"
        PATTERN "*.map"
    PATTERN "CMakeFiles" EXCLUDE
)

################ Function to convert output file to .bin and .srec ####################

function(convert_bin_to_srec app_name)

    set(BIN_FILE
        "${CMAKE_CURRENT_BINARY_DIR}/${app_name}.bin"
    )

    set(SREC_FILE
        "${CMAKE_CURRENT_BINARY_DIR}/${app_name}.srec"
    )

    add_custom_command(
        TARGET ${app_name}
        POST_BUILD
        BYPRODUCTS ${BIN_FILE} ${SREC_FILE}

        COMMAND ${CMAKE_OBJCOPY}
                -O binary
                --remove-section .resource_table
                --remove-section .resource_table1
                --remove-section .resource_table2
                $<TARGET_FILE:${app_name}>
                ${BIN_FILE}

        COMMAND ${CMAKE_OBJCOPY}
                -O srec
                --srec-forceS3
                --remove-section .resource_table
                --remove-section .resource_table1
                --remove-section .resource_table2
                $<TARGET_FILE:${app_name}>
                ${SREC_FILE}

        COMMENT "Generating ${app_name}.bin and ${app_name}.srec"
        VERBATIM
    )

endfunction()

function(add_subdirectory_from_list list_app)
    foreach(app IN LISTS ${list_app})
        add_subdirectory(sample_apps/${app})
    endforeach()
endfunction()

#######################################################################################
# Add subdirectory for applications below
if(ENABLE_OPENAMP)
    add_subdirectory(libraries/libmetal)
    add_subdirectory(libraries/openamp)
    add_custom_target(openamp_full)
    add_dependencies(openamp_full libmetal_build openamp_build)
    add_dependencies(freertos_bsp openamp_full)
endif()

set(SAMPLE_APPS
    hello_world
    uart_app
    logging_app
    mpu_app
    gpio_app
    # ak4619_app
    # cpp_app
    i2c_app
    spi_app
    can_app
    # sys_dmac_app
    # rt_dmac_app
    # swdt_app
    # wwdt_app
    # smmu_app
    # wcrc_app
    utils_app
    # taud_app
    # ecm_app
    # sensor_app
    dummy_app
    # audio_app
    # gic_app  # TODO: port to R_DMAC_Open/Transfer/Close
    generic_timer_app
    pwm_app
)

# RPMsg samples need libmetal and OpenAMP, which are only built when
# ENABLE_OPENAMP is set.
if(ENABLE_OPENAMP)
    list(APPEND SAMPLE_APPS virtio_rpmsg)
    list(APPEND SAMPLE_APPS rpmsg_sample)
endif()

# EtherCAT master sample needs the KickCAT library, which is only built when
# ENABLE_ETHERCAT_KICKCAT is set.
if(ENABLE_ETHERCAT_KICKCAT)
    add_subdirectory(libraries/ethercat_kickcat)
    list(APPEND SAMPLE_APPS ethercat_app)
endif()

add_subdirectory_from_list(SAMPLE_APPS)

add_subdirectory(Blinky)

# TODO: Delete application makefile
# TODO: Remove porting code in Kernel
# TODO: Remove rcar code in FreeRTOS_POSIX repo
