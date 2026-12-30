# FreeRTOS R-Car Gen4 CR52 Software packages

This repository contains FreeRTOS software packages for Renesas R-Car Gen4 CR52 platforms.

## Repository Structure

```text
FreeRTOS/
├── Demo/
│   └── R-Car_Gen4_CR52/
├── Source/                 # FreeRTOS Kernel (Git Submodule)
└── ...
```

---

# Getting Started

## Clone Repository with Submodules

### Option 1: Clone a New Repository

When cloning the repository for the first time, use:

```bash
git clone --recurse-submodules https://github.com/renesas-rdk/rcar_v4h_freertos_bsp.git
```

This command automatically clones all required submodules.

Verify that all submodules have been downloaded:

```bash
git submodule status
```

---

### Option 2: Existing Repository Missing Submodules

If the repository has already been cloned without submodules:

```bash
git submodule update --init --recursive
```

If submodule URLs have changed:

```bash
git submodule sync --recursive
git submodule update --init --recursive
```

Verify submodule status:

```bash
git submodule status
```

---

# Windows Build Environment Setup

If you intend to build this project in Linux environment, please skip this setup. The project has been validated on Windows using the software versions shown below.

## Required Software

| Software | Example Location | Verified Version |
|-----------|------------------|------------------|
| CMake | `C:\Program Files\CMake\bin\cmake.exe` | 3.31.12 |
| GNU Make | `C:\Workspace\GnuWin32\bin\make.exe` | 3.81 |
| Arm GNU Toolchain | `C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\13.3 rel1\bin\arm-none-eabi-gcc.exe` | 13.3.Rel1 |

---

## Verify Installation

Open Windows PowerShell and verify the installation paths:

```powershell
where.exe cmake
where.exe make
where.exe arm-none-eabi-gcc
```

Expected output:

```text
C:\Program Files\CMake\bin\cmake.exe
C:\Workspace\GnuWin32\bin\make.exe
C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\13.3 rel1\bin\arm-none-eabi-gcc.exe
```

Check software versions:

```powershell
cmake --version
make --version
arm-none-eabi-gcc --version
```

---

## Configure Windows PATH

The following directories must be added to the Windows PATH environment variable:

```text
C:\Program Files\CMake\bin
C:\Workspace\GnuWin32\bin
C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\13.3 rel1\bin
```

After updating the PATH:

1. Close all PowerShell windows.
2. Open a new PowerShell window.
3. Verify the tools again using:

```powershell
where.exe cmake
where.exe make
where.exe arm-none-eabi-gcc
```

### Note

The following commands must be executable from PowerShell:

```powershell
cmake
make
arm-none-eabi-gcc
```

If any command is not recognized, check your PATH configuration.

---

# Build Instructions

Navigate to the demo folder:

```bash
cd <your repo path>/FreeRTOS/Demo/R-Car_Gen4_CR52
```

Create a build directory:

```bash
mkdir -p build
cd build
```

Generate build files:

```bash
cmake -G "Unix Makefiles" \
    -DCMAKE_TOOLCHAIN_FILE="../toolchain_arm_none_eabi.cmake" \
    -DENABLE_OPENAMP=1 \
    -DLIBRARY_LOG_LEVEL=1 \
    -DCACHE_ENABLE=1 \
    -DRAM_REGION=1 \
    ..
```

List available targets:

```bash
make help
```

Build a target:

```bash
make <target>
```

Example:

```bash
make hello_world
```

---

# Build Configuration Options

| Option | Description |
|----------|-------------|
| BSP_STARTUP_DELAY_MS | Startup delay before FreeRTOS initialises anything (e.g. let Linux finish booting first). Supported value: 0..300000 (ms), 0 = no delay
| ENABLE_OPENAMP | Enable OpenAMP support |
| ENABLE_ETHERCAT_KICKCAT | Enable the KickCAT EtherCAT master (AVB0 driver, KickCAT library fetched from GitHub, samples `ethercat_app/ethercat_kickcat_data`, `ethercat_app/ethercat_kickcat_foe` and `ethercat_app/ethercat_kickcat_timing`). Supported value: 0, 1 (default: off) |
| ETHERCAT_KICKCAT_OPT | Optimization flag for the EtherCAT targets only (AVB0 driver, KickCAT library, EtherCAT samples); the rest of the BSP keeps -O0. Used when ENABLE_ETHERCAT_KICKCAT=1. Supported value: -O0, -O1, -O2, -O3, -Os (default: -O2) |
| LIBRARY_LOG_LEVEL | Logging verbosity level |
| CACHE_ENABLE | Enable cache configuration (optional parameter, default value is '1'). Supported value: 0, 1|
| TCM_ENABLE | Enable TCM for CPU CR52 (optional parameter, default value is '1'). Supported value: 0, 1|
| RAM_REGION | Select RAM execution region (optional parameter, default value is '1'). Supported value: 0, 1 |
| BSP_PLATFORM | Select platform device (optional parameter, default value is 'RCAR_GEN4'). Supported platforms: RCAR_GEN4 |
| BSP_RCAR_DEVICE | Select target device (optional parameter, default value is 'V4H'). Supported devices: V4H |
| BSP_BOARD | Select target evaluation board (optional parameter, default value is 'v4h_sparrowhawk'): Supported boards: V4H_SparrowHawk, V4H_WhiteHawk |
| BSP_SERIAL_LOG_BAUDRATE | Specific serial Baudrate for FreeRTOS log print (optional parameter, default value is '921600' for V4H_WhiteHawk board and '115200' for others board)

Example:

```text
RAM_REGION=0   Execute from R-Car Gen4 RT-VRAM1
RAM_REGION=1   Execute from R-Car Gen4 DRAM
```

---

# Clean Build

## Windows PowerShell

```powershell
Remove-Item build -Recurse -Force
```

## Linux

```bash
rm -rf build
```

After cleaning:

```bash
mkdir build
cd build
```

Re-run the CMake configuration command.

---

# Troubleshooting

## FreeRTOS Source Directory Is Empty

Initialize submodules:

```bash
git submodule update --init --recursive
```

---

## Submodule URL Changed

Synchronize and reinitialize:

```bash
git submodule sync --recursive
git submodule update --init --recursive
```

---

## 'cmake' Is Not Recognized

Verify installation:

```powershell
where.exe cmake
```

Ensure the CMake installation directory is added to PATH.

---

## 'make' Is Not Recognized

Verify installation:

```powershell
where.exe make
```

Ensure the GNU Make installation directory is added to PATH.

---

## 'arm-none-eabi-gcc' Is Not Recognized

Verify installation:

```powershell
where.exe arm-none-eabi-gcc
```

Ensure the Arm GNU Toolchain installation directory is added to PATH.

---

## CMake Cannot Find Toolchain

Verify that the following file exists:

```text
FreeRTOS/Demo/R-Car_Gen4_CR52/toolchain_arm_none_eabi.cmake
```

Ensure the CMake option is specified correctly:

```bash
-DCMAKE_TOOLCHAIN_FILE="../toolchain_arm_none_eabi.cmake"
```

---

# Supported Platform

- Renesas R-Car Gen4 CR52
- FreeRTOS
- ARM GNU Toolchain
- CMake Build System
- Windows PowerShell
- Linux

---

# License

Unless a file states otherwise, this project is released under the MIT License
(see [LICENSE.md](LICENSE.md)). Each file's SPDX identifier and copyright header take
precedence. Third-party components keep their own licenses, including:

| Component | Location | License |
|---|---|---|
| FreeRTOS Kernel | `FreeRTOS/Source` (submodule) | MIT |
| Arm CMSIS 5 | `FreeRTOS/Demo/R-Car_Gen4_CR52/CMSIS_5` | Apache-2.0 |
| newlib heap (Dave Nadler) | `FreeRTOS/Demo/R-Car_Gen4_CR52/common/heap_useNewlib.c` | BSD-style, see file header |
| libmetal, OpenAMP | downloaded at build time | BSD-3-Clause |
| KickCAT | downloaded at build time when `ENABLE_ETHERCAT_KICKCAT=1` | CeCILL-C, see below |

## Third-party: KickCAT

When `ENABLE_ETHERCAT_KICKCAT=1`, the build downloads and links the KickCAT EtherCAT master stack
(https://github.com/leducp/KickCAT, commit `cb853f8bdb326c8ddc7da384088dda6182050f1d`, set by `KICKCAT_GIT_TAG`).

- KickCAT is licensed under the **CeCILL-C Free Software License Agreement, version 1.0**.
  A copy is in [FreeRTOS/Demo/R-Car_Gen4_CR52/libraries/ethercat_kickcat/LICENSE_KickCAT](FreeRTOS/Demo/R-Car_Gen4_CR52/libraries/ethercat_kickcat/LICENSE_KickCAT).
- The KickCAT sources are used unmodified. The AVB0 driver (`drivers/ethercat_kickcat`) and the EtherCAT sample apps
  (`sample_apps/ethercat_app`) are separate modules under this repository's MIT license.
- Anyone who distributes a binary that contains KickCAT must include a copy of the CeCILL-C license and its warranty and
  liability notice (Articles 8 and 9), and give access to the KickCAT source code (the link and commit above).
  If you modify the KickCAT sources, those modifications are governed by CeCILL-C.
