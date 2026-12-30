#
# Copyright (c) 2026 Renesas Electronics Corporation
#
# SPDX-License-Identifier: MIT
#

# KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT), built for
# the CR52 with the KickOS OS layer. Only the master sources are compiled; the
# Ethernet port (AVB0) is drivers/ethercat_kickcat.
# KickCAT is licensed under CeCILL-C v1.0, not MIT: see LICENSE_KickCAT in this
# folder. The KickCAT sources are used unmodified.

include(FetchContent)

set(KICKCAT_GIT_TAG cb853f8bdb326c8ddc7da384088dda6182050f1d CACHE STRING "KickCAT commit to build")

FetchContent_Declare(kickcat_src
    GIT_REPOSITORY    https://github.com/leducp/KickCAT.git
    GIT_TAG           ${KICKCAT_GIT_TAG}
    # Fetch sources only: KickCAT's own CMake project targets Linux/Windows hosts.
    SOURCE_SUBDIR     _no_cmake_
)
FetchContent_MakeAvailable(kickcat_src)

set(KICKCAT_LIB ${kickcat_src_SOURCE_DIR}/lib)

add_library(ethercat_kickcat STATIC
    ${KICKCAT_LIB}/src/Frame.cc
    ${KICKCAT_LIB}/src/protocol.cc
    ${KICKCAT_LIB}/src/Mailbox.cc
    ${KICKCAT_LIB}/src/SIIParser.cc
    ${KICKCAT_LIB}/src/CoE/protocol.cc
    ${KICKCAT_LIB}/src/CoE/OD.cc
    ${KICKCAT_LIB}/src/CoE/mailbox/request.cc
    ${KICKCAT_LIB}/src/CoE/mailbox/response.cc
    ${KICKCAT_LIB}/src/FoE/protocol.cc
    ${KICKCAT_LIB}/src/FoE/mailbox/request.cc
    ${KICKCAT_LIB}/src/FoE/mailbox/response.cc
    ${KICKCAT_LIB}/src/OS/KickOS/Time.cc
    ${KICKCAT_LIB}/src/OS/KickOS/Mutex.cc
    ${KICKCAT_LIB}/src/OS/Timer.cc
    ${KICKCAT_LIB}/src/OS/Time.cc
    ${KICKCAT_LIB}/master/src/AbstractLink.cc
    ${KICKCAT_LIB}/master/src/Link.cc
    ${KICKCAT_LIB}/master/src/Bus.cc
    ${KICKCAT_LIB}/master/src/Slave.cc
    ${KICKCAT_LIB}/master/src/dc.cc
    ${KICKCAT_LIB}/master/src/Diagnostics.cc
    ${KICKCAT_LIB}/master/src/CoE.cc
    ${KICKCAT_LIB}/master/src/MailboxSequencer.cc
    ${KICKCAT_LIB}/master/src/FoE.cc
    ${KICKCAT_LIB}/master/src/Gateway.cc
    ${KICKCAT_LIB}/master/src/MasterOD.cc
    ${KICKCAT_LIB}/master/src/Prints.cc
)

target_compile_definitions(ethercat_kickcat PUBLIC KICKOS)

target_compile_options(ethercat_kickcat
    PUBLIC
        $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17>
    PRIVATE
        ${ETHERCAT_KICKCAT_OPT}
        -ffunction-sections -fdata-sections
        -ffile-prefix-map=${kickcat_src_SOURCE_DIR}=kickcat
)

target_include_directories(ethercat_kickcat
    PUBLIC
        ${KICKCAT_LIB}/include
        # Not include/kickcat/OS: its Time.h would shadow <time.h> on case-insensitive file systems.
        ${KICKCAT_LIB}/include/kickcat
        ${KICKCAT_LIB}/master/include
        ${KICKCAT_LIB}/master/include/kickcat
        ${KICKCAT_LIB}/slave/include
        ${KICKCAT_LIB}/slave/include/kickcat
)
