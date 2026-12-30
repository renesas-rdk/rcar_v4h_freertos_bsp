#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#
set(app_name "smmu_app")

add_executable(${app_name}
    main.c
)

target_compile_definitions(${app_name}
    PUBLIC

)

# Essential libraries to link with
target_link_libraries(${app_name}
    freertos_bsp m
)

# Add output program address map file
target_link_options(${app_name}
    PUBLIC
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${app_name}.map
)

convert_bin_to_srec(${app_name})

#------------------------------------------------------------------------------
# SMMU RT CORE
#------------------------------------------------------------------------------

set(app_name "smmu_rt_core_app")
# set(TEMP_LDFILE ${BSP_DIR}/common/linker/lscript_rt-vram1.ld)

add_executable(${app_name}
    smmu_core.c
)

target_compile_definitions(${app_name}
    PUBLIC
        APP_CORE_ID=${CORE}
)

target_link_libraries(${app_name}
    freertos_bsp
    m
)

# set_target_properties(${app_name} PROPERTIES
#     LINK_OPTIONS ""
#     LINK_FLAGS "-lnosys --specs=nosys.specs \
#                 -L${BSP_DIR}/common/linker/ \
#                 -T ${TEMP_LDFILE} \
#                 -Wl,--no-warn-rwx-segments"
# )

target_link_options(${app_name} BEFORE
    PRIVATE
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${app_name}.map
)

convert_bin_to_srec(${app_name})

set(app_name "smmu_rt_dmac_app")

add_executable(${app_name}
    rtdmac_main.c
)

target_compile_definitions(${app_name}
    PUBLIC

)

# Essential libraries to link with
target_link_libraries(${app_name}
    freertos_bsp m
)

# Add output program address map file
target_link_options(${app_name}
    PUBLIC
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${app_name}.map
)

convert_bin_to_srec(${app_name})
