#!/bin/sh
# Copyright (c) 2026 Renesas Electronics Corporation
# SPDX-License-Identifier: MIT
#
# Read-only survey of the V4H Linux side.  Run it on the target as root and
# paste the output; nothing here writes to the system or to shared memory.
#
#     ./scripts/check_target.sh            # channel 0
#     ./scripts/check_target.sh 1          # channel 1

set -u

CH="${1:-0}"
BASE=$((0x96600000 + CH * 0x100000))
BASE_HEX=$(printf '%x' "$BASE")

say() { printf '\n=== %s ===\n' "$1"; }

# /proc/iomem reports every range as 00000000-00000000 to unprivileged
# readers, and /dev/mem cannot be opened at all.  Both of those sections are
# the ones that decide whether the window is usable, so a non-root run is
# worse than useless: it looks like an answer and is not one.
if [ "$(id -u)" -ne 0 ]; then
    echo "*********************************************************************"
    echo "NOT RUNNING AS ROOT."
    echo "  /proc/iomem will show every range as 00000000-00000000 and the"
    echo "  resource-table dump will fail.  Re-run with sudo:"
    echo "      sudo $0 ${CH}"
    echo "*********************************************************************"
fi

say "kernel"
uname -a
printf 'page size: '; getconf PAGESIZE

say "build prerequisites (this board compiles the client itself)"
for t in gcc make cmake git; do
    if command -v "$t" >/dev/null 2>&1; then
        printf '%-6s %s\n' "$t" "$("$t" --version 2>&1 | head -1)"
    else
        printf '%-6s MISSING\n' "$t"
    fi
done
# libmetal's Linux backend will not configure without this one.
if [ -f /usr/include/sysfs/libsysfs.h ]; then
    echo 'libsysfs-dev  present'
else
    echo 'libsysfs-dev  MISSING -> sudo apt install libsysfs-dev'
fi
printf 'libc    '; ldd --version 2>/dev/null | head -1 || echo unknown

say "UIO support"
if [ -d /sys/class/uio ]; then
    for u in /sys/class/uio/uio*; do
        [ -e "$u" ] || { echo "no /dev/uioN present"; break; }
        printf '%s  name=%s  addr=%s  size=%s\n' \
            "$(basename "$u")" \
            "$(cat "$u/name" 2>/dev/null)" \
            "$(cat "$u/maps/map0/addr" 2>/dev/null)" \
            "$(cat "$u/maps/map0/size" 2>/dev/null)"
    done
else
    echo "/sys/class/uio missing -> CONFIG_UIO is not enabled"
fi

say "platform devices that look like the rpmsg window"
ls /sys/bus/platform/devices/ 2>/dev/null | grep -Ei 'rpmsg|uio|vring' || echo "none"

say "generic-uio driver binding"
if [ -d /sys/bus/platform/drivers/uio_pdrv_genirq ]; then
    printf 'devices bound: '
    ls /sys/bus/platform/drivers/uio_pdrv_genirq/ | grep -vE '^(bind|unbind|uevent|module)$' | wc -l
else
    echo "uio_pdrv_genirq not loaded"
fi
# The driver only probes "generic-uio" nodes when of_id is set.  It can come
# from the kernel command line or from a modprobe.d drop-in; a BSP that
# already exposes UIO devices has it somewhere, and a new node inherits it.
printf 'bootargs: '; cat /proc/cmdline
echo '--- of_id setting ---'
cat /sys/module/uio_pdrv_genirq/parameters/of_id 2>/dev/null \
    || echo '(parameter not readable)'
grep -rs 'uio_pdrv_genirq' /etc/modprobe.d/ /lib/modprobe.d/ 2>/dev/null \
    || echo '(no modprobe.d drop-in)'

say "memory banks the kernel was given"
for n in /proc/device-tree/memory@*/reg; do
    [ -e "$n" ] || { echo "(no memory@ nodes)"; break; }
    printf '%s: ' "$(basename "$(dirname "$n")")"
    od -An -tx8 --endian=big "$n" 2>/dev/null || od -An -tx1 "$n"
done

say "reserved-memory from the device tree"
if [ -d /proc/device-tree/reserved-memory ]; then
    for n in /proc/device-tree/reserved-memory/*/reg; do
        [ -e "$n" ] || break
        printf '%-28s ' "$(basename "$(dirname "$n")")"
        od -An -tx8 --endian=big "$n" 2>/dev/null || od -An -tx1 "$n"
    done
    echo "--- nodes without a reg (dynamic allocation) ---"
    ls /proc/device-tree/reserved-memory
else
    echo "no reserved-memory node"
fi

say "is 0x${BASE_HEX} carved out of System RAM?"
# Needs root; see the banner at the top.
grep -i 'System RAM' /proc/iomem | head -40
echo "--- any node already claiming the window ---"
grep -i "^0*${BASE_HEX}" /proc/iomem || echo "nothing claims 0x${BASE_HEX}"

say "CONFIG_STRICT_DEVMEM (affects the -M fallback)"
if [ -f /proc/config.gz ]; then
    zcat /proc/config.gz | grep -E 'CONFIG_(UIO|UIO_PDRV_GENIRQ|STRICT_DEVMEM|IO_STRICT_DEVMEM|DEVMEM)=' || true
elif [ -f "/boot/config-$(uname -r)" ]; then
    grep -E 'CONFIG_(UIO|UIO_PDRV_GENIRQ|STRICT_DEVMEM|IO_STRICT_DEVMEM|DEVMEM)=' "/boot/config-$(uname -r)" || true
else
    echo "kernel config not exposed; check the BSP defconfig instead"
fi

say "open-amp / libmetal already installed?"
# Only informational: build_deps.sh stages its own copy under out/sysroot and
# the Makefile prefers that, so a distro copy of the wrong version is ignored
# rather than silently mixed in.
ls /usr/lib/libmetal* /usr/lib/libopen_amp* /usr/lib/*/libmetal* \
   /usr/lib/*/libopen_amp* /usr/local/lib/libmetal* /usr/local/lib/libopen_amp* \
   2>/dev/null || echo "not installed system-wide (fine, build_deps.sh stages its own)"

say "resource table published by the CR52 at 0x${BASE_HEX}"
if command -v devmem2 >/dev/null 2>&1; then
    echo "version:"; devmem2 "0x${BASE_HEX}" w
    echo "num:";     devmem2 "$(printf '0x%x' $((BASE + 4)))" w
    echo "kick Linux->CR (+0x500):"; devmem2 "$(printf '0x%x' $((BASE + 0x500)))" w
    echo "kick CR->Linux (+0x504):"; devmem2 "$(printf '0x%x' $((BASE + 0x504)))" w
elif command -v busybox >/dev/null 2>&1; then
    echo "version:"; busybox devmem "0x${BASE_HEX}" 32
    echo "num:";     busybox devmem "$(printf '0x%x' $((BASE + 4)))" 32
    echo "kick Linux->CR (+0x500):"; busybox devmem "$(printf '0x%x' $((BASE + 0x500)))" 32
    echo "kick CR->Linux (+0x504):"; busybox devmem "$(printf '0x%x' $((BASE + 0x504)))" 32
else
    echo "neither devmem2 nor busybox devmem available; skipped"
fi

say "existing rpmsg kernel stack (not used by this client, informational)"
ls /dev/rpmsg* 2>/dev/null || echo "no /dev/rpmsg* nodes"
ls /sys/class/remoteproc/ 2>/dev/null || echo "no remoteproc instances"

echo
echo "done"
