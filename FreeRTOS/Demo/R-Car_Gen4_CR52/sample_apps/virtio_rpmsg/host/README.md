<!-- cspell:disable -->
# R-Car V4H — Linux userspace OpenAMP/RPMsg client (polling mode)

Peer of the CR52 sample `sample_apps/virtio_rpmsg/virtio_rpmsg_echo.c`. The
process **is** the VirtIO driver: it links open-amp and libmetal directly,
maps the CR52 shared window and polls two flags. No kernel remoteproc, no
`virtio_rpmsg_bus`, no `rpmsg_char`, no mailbox.

That is the whole point. The kernel RPMsg stack is driven by an interrupt
kick, and this V4H setup has no MFIS IRQ wired up, so the stock stack would
have to be modified before it could work at all.

This directory is self-contained: nothing outside it is needed to build or
run.

---

## Layout

| Path | Contents |
|---|---|
| `include/openamp_rpmsg_cfg.h` | The shared-memory contract: slice bases, offsets, vring geometry, service name |
| `include/rsc_table.h` | Resource-table layout, byte-identical to the CR52, with compile-time asserts |
| `include/platform_info.h` | Platform API and private data |
| `src/rcar_v4h_rproc.c` | `remoteproc_ops`: UIO or `/dev/mem` backend, flag-based `notify` and `poll` |
| `src/platform_info.c` | Attach to the CR52 table, create the VirtIO driver, poll loop |
| `src/main.c` | The echo client |
| `src/helper.c` | `metal_init` / `metal_finish` |
| `dts/rpmsg-uio-overlay.dts` | RPMsg reserved-memory device tree overlay |
| `scripts/build_deps.sh` | Build libmetal and open-amp at the version the CR52 pins |
| `scripts/check_target.sh` | Read-only survey of the target, run this first |
| `BUILD_CROSS.md` | Cross-compiling with the R-Car Yocto SDK, start to finish |

---

## The contract

Every address below is derived from the channel slice base, and every value
mirrors the CR52 BSP. The authoritative copies live in
`common/include/v4h/device_memory_map.h` and `drivers/virtio/rsc_table.c`.

```
ch0 0x96600000   ch1 0x96700000   ch2 0x96800000
  + 0x00000   resource table
  + 0x00500   kick flag  Linux -> CR52
  + 0x00504   kick flag  CR52  -> Linux
  + 0x10000   vring 0, CR52 -> Linux   (Linux RX)
  + 0x20000   vring 1, Linux -> CR52   (Linux TX)
  + 0x30000   RPMsg buffer pool, 0x40000 byte
```

| Role | Linux (CA76) | CR52 (FreeRTOS) |
|---|---|---|
| VirtIO role | `VIRTIO_DEV_DRIVER` | `VIRTIO_DEV_DEVICE` |
| Owns the resource table | no, attaches | yes, `init_resource_table()` |
| Writes | `+0x500` | `+0x504` |
| Polls and clears | `+0x504` | `+0x500` |
| Service name | `rpmsg-client-sample` | `rpmsg-client-sample` |
| Announces the service | no | yes |

Flag encoding, the same in both directions: bit 0 is "kick pending", bits 15:1
carry the notify id, and the reader clears the whole word. `RSC_NOTIFY_ID_ANY`
is accepted by both ends.

Other fixed values: vring align `0x1000`, 256 descriptors per vring,
`RPMSG_BUFFER_SIZE` 512, usable payload **496 byte**, vdev notifyid 31, vring
notifyids 1 and 2, `VIRTIO_RPMSG_F_NS` advertised.

### Versions are not negotiable

open-amp and libmetal must be **v2024.10.0**, the tag pinned by
`FreeRTOS/Demo/R-Car_Gen4_CR52/libraries/{libmetal,openamp}/CMakeLists.txt`.
A different major version changes the resource-table handling and the
`VIRTIO_DEV_*` API. `scripts/build_deps.sh` pins it for you.

---

## Bring-up, in order

### 0. Prove the CR52 side on its own

```sh
# on the CR52, build and run the on-chip front end <-> back end sample
make virtio_rpmsg
```

It exercises the memory map, the vrings and the kick flags with no Linux
involvement. If this fails, nothing on the Linux side can work and the fault
is on the CR52.

### 1. Survey the Linux target

```sh
./scripts/check_target.sh        # add a channel index for ch1/ch2
```

### 2. Device tree and kernel

Linux needs two things from the boot flow:

1. **A UIO device per channel slice**, so the client can map it.
2. **The shared window kept away from the Linux allocator.** The CR52 is
   started by U-Boot *before* Linux and publishes its resource table straight
   away. If the window is ordinary System RAM, Linux reuses those pages while
   it boots and the client then reads an all-zero table
   (`resource table version is 0, expected 1`). The CR52 image at
   `0x40100000` needs the same protection: U-Boot passes DRAM bank 0 to Linux
   as `0x40000000-0xBFFFFFFF`, overriding the `memory@48000000` node in the
   dtb (`dmesg | grep 'node   0'`).

Kernel configuration and bootargs:

- `CONFIG_UIO=y`, `CONFIG_UIO_PDRV_GENIRQ=y`
- `uio_pdrv_genirq.of_id=generic-uio`
- `cma=640M`. The Yocto kernel defaults to `CONFIG_CMA_SIZE_MBYTES=1024`,
  placed at `0x80000000-0xBFFFFFFF`, around the RPMsg window. Once
  `0x96600000-0x969FFFFF` is reserved, the largest free block below 4 GiB is
  about 742 MiB, so a 1 GiB pool no longer fits. A running system uses about
  530 MiB of it (`grep -i cma /proc/meminfo`).

#### 2.1 Overlay: `dts/rpmsg-uio-overlay.dts`

| Fragment | Target | Content |
|---|---|---|
| `fragment@0` | `/` | `/reserved-memory/rpmsg@96600000`, `reg = <0x0 0x96600000 0x0 0x400000>`, `no-map`, covering ch0..ch2 and the tail of the window |
| `fragment@1` | `/soc` | `rpmsg-shm@96600000`, `@96700000`, `@96800000`: `compatible = "generic-uio"`, one 1 MiB slice each, no `interrupts` (the link is polled) |

Build it and merge it on top of the board dtb and the default UIO overlay
that the stock image boots with:

```sh
dtc -@ -I dts -O dtb -o dts/rpmsg-uio-overlay.dtbo dts/rpmsg-uio-overlay.dts
fdtoverlay -i /boot/r8a779g3-sparrow-hawk.dtb \
           -o /boot/r8a779g3-sparrow-hawk-rpmsg-uio.dtb \
           /boot/r8a779g3-sparrow-hawk-uio.dtbo dts/rpmsg-uio-overlay.dtbo
```

Use the `r8a779g3-sparrow-hawk.dtb` that is in `/boot` **on the board**. The
R-Car SDK build of the same file name is a different tree (its own
`/reserved-memory`, CMA at `0x80000000`, many extra UIO nodes) and does not
match the kernel the board runs.

#### 2.2 Known issue: `range;` instead of `ranges;`

> **The overlay deliberately contains `range;` in `/reserved-memory`.** The
> devicetree specification requires `ranges;`.

With a valid `ranges;`, kernel `6.18.6-yocto-standard` on Sparrow Hawk hangs
right after U-Boot prints `Starting kernel ...`, with no output even with
`earlycon`. It hangs as soon as `/reserved-memory` holds **any** child region,
at any address and with or without `no-map`. An empty `/reserved-memory` boots
fine. The root cause is not known yet. The default
`r8a779g3-sparrow-hawk-uio.dtbo` has the same `range;` spelling, which is why
the stock image boots.

What the workaround does and does not do:

- Without `ranges` the kernel rejects the whole node, so **nothing under
  `/reserved-memory` is reserved**. The node is kept only to document the
  intended layout. `dmesg` shows:
  ```
  OF: reserved mem: Reserved memory: unsupported node format, ignoring
  ```
- `/sys/firmware/devicetree/base/reserved-memory/rpmsg@96600000` exists anyway.
  It only shows that the node is in the dtb, not that the memory is reserved.
- The real reservation is made from U-Boot with `fdt rsvmem` (section 2.3).
  That goes through the FDT header's memreserve map, not `/reserved-memory`,
  and does not trigger the hang.
- `no-map` is not in effect. The window stays in the kernel linear map as
  reserved System RAM. The UIO mapping is still uncached, but the `-M`
  `/dev/mem` fallback needs `CONFIG_STRICT_DEVMEM` off.
- Do not "fix" the spelling to `ranges;` until the hang is understood: the
  board stops booting.

#### 2.3 U-Boot environment

`bootcmd` starts the CR52 through `rproc`, then boots Linux from the merged
dtb with both shared regions reserved:

```
setenv bootargs 'rw root=/dev/mmcblk0p1 rootwait uio_pdrv_genirq.of_id=generic-uio cma=640M'

setenv freertos_start 'rproc init 0; ext4load mmc 0:1 0x40100000 /boot/cr52_freertos_firmware/app.bin; rproc load 0 0x40100000 ${filesize}; rproc start 0'

setenv bootcmd_rpmsg 'load mmc 0:1 0x50000000 /boot/Image; load mmc 0:1 0x57000000 /boot/r8a779g3-sparrow-hawk-rpmsg-uio.dtb; fdt addr 0x57000000; fdt resize 0x1000; fdt rsvmem add 0x96600000 0x400000; fdt rsvmem add 0x40100000 0xa00000; booti 0x50000000 - 0x57000000'

setenv bootcmd 'run freertos_start; run bootcmd_rpmsg'
saveenv
```

| Step | Why |
|---|---|
| `fdt resize 0x1000` | Room for the new memreserve entries and U-Boot's own fixups |
| `fdt rsvmem add 0x96600000 0x400000` | RPMsg window, ch0..ch2 plus tail, `SHARED_CH_RAM_BASE` in `device_memory_map.h` |
| `fdt rsvmem add 0x40100000 0xa00000` | CR52 execution RAM, `dram_base_addr` in `common/linker/lscript_dram.ld` (default `-DRAM_REGION=1`). Drop it when the CR52 runs from RT-VRAM1 (`-DRAM_REGION=0`) |
| `booti ... - 0x57000000` | The dtb address must match the `load` and `fdt addr` above |
| `bootcmd_orig` | The stock FIT boot, kept to fall back to: `run bootcmd_orig` |

For a one-off debug boot, add `earlycon ignore_loglevel` to `bootargs`.

Check the result in U-Boot before booting (`fdt rsvmem print`), and once the
CR52 has started, check that the table is there (the first two words read
`00000001`):

```
=> md.l 0x96600000 0x4
```

#### 2.4 Verify on Linux

```sh
# reservations made by fdt rsvmem
sudo cat /sys/kernel/debug/memblock/reserved | grep -iE '966|401'
#   0x0000000096600000..0x00000000969fffff ...
#   0x0000000040100000..0x0000000040afffff ...
grep -i cma /proc/meminfo                       # CmaTotal: 655360 kB

# UIO devices, one per channel
for u in /sys/class/uio/uio*; do
    echo "$u $(cat $u/name) $(cat $u/maps/map0/addr) $(cat $u/maps/map0/size)"
done
ls /sys/bus/platform/devices/ | grep rpmsg
#   96600000.rpmsg-shm  96700000.rpmsg-shm  96800000.rpmsg-shm
```

The libmetal device name is `<addr>.<node-name>` and must match `-u` exactly.
`uioN` numbering is not stable across boots, so always go by name.

### 3. Build

There are two ways to build. Both produce the same `rpmsg_v4h_client`, linked
against libmetal and open-amp **v2024.10.0** (see "Versions are not
negotiable" above).

| | 3.1 Cross build | 3.2 Native build on the board |
|---|---|---|
| Runs on | x86_64 Linux build host | the V4H board itself |
| Toolchain | R-Car Yocto SDK | the board's own `gcc` |
| Best for | release builds, a minimal rootfs without a compiler | quick iteration on a board with a full distro rootfs (e.g. Ubuntu) |
| Guide | **`BUILD_CROSS.md`** | below |

`scripts/build_deps.sh` handles both. It picks its mode from the environment:
Yocto SDK if `OECORE_NATIVE_SYSROOT` is set, plain cross if `CROSS_COMPILE` is
set, and native otherwise.

#### 3.1 Cross build with the Yocto SDK

Follow **`BUILD_CROSS.md`**. It covers generating the SDK with the
`sysfsutils` libmetal needs, installing it, building, checking the glibc
version against the board, deploying, and a table of build errors. Short
version, once the SDK is installed:

```sh
. $HOME/v4h-sdk/environment-setup-aarch64-poky-linux
./scripts/build_deps.sh                 # libmetal + open-amp v2024.10.0
make PREFIX=$PWD/out/sysroot/usr
scp rpmsg_v4h_client root@<board>:/usr/bin/
```

#### 3.2 Native build on the board

**Software to install.** On an Ubuntu/Debian rootfs:

```sh
sudo apt update
sudo apt install build-essential cmake git pkg-config libsysfs-dev
# optional, for building the device-tree overlay on the board (section 2.1)
sudo apt install device-tree-compiler
```

| Package | Why |
|---|---|
| `build-essential` | `gcc`, `make`, libc headers |
| `cmake` (≥ 3.13), `git` | `build_deps.sh` clones and builds libmetal and open-amp |
| `pkg-config` | helps cmake locate optional system libraries; harmless if unused |
| `libsysfs-dev` | libmetal's Linux backend hard-requires libsysfs (`find_package(LibSysFS REQUIRED)`) |
| `device-tree-compiler` | `dtc` / `fdtoverlay`, only for section 2.1 |

On a Yocto rootfs, the image needs the equivalent packages:
`IMAGE_INSTALL:append = " packagegroup-core-buildessential cmake git pkgconfig sysfsutils-dev"`.

> **Do not use the distribution's `libmetal-dev` / `libopen-amp-dev`.** Their
> version does not match the `v2024.10.0` the CR52 firmware pins, and the
> mismatch shows up as resource-table or link errors that look like a
> memory-map bug. Build the pinned tag with `build_deps.sh`, as below. If those
> packages are installed, the `PREFIX=` in step 3 makes sure the pinned copies
> are found first.

**Steps.** As a normal user in the copied `host/` directory:

```sh
# 1. copy the sources to the board (from the PC), or git clone the repo there
scp -r host/ ubuntu@<board>:~/openAMP_build/

# 2. on the board: build libmetal + open-amp v2024.10.0 into ./out/sysroot/usr. Need to build once
cd ~/openAMP_build
./scripts/build_deps.sh                  # prints "mode: native"

# 3. build the client against that staging prefix. Need to build every RPMsg application update
make PREFIX=$PWD/out/sysroot/usr

# 4. check, then run as root (section 4)
file rpmsg_v4h_client                    # ELF 64-bit LSB ..., ARM aarch64
sudo ./rpmsg_v4h_client -s 5 -m hello
```

Notes:

- `build_deps.sh` clones from GitHub, so the board needs network access. If it
  has none, clone `libmetal` and `open-amp` at tag `v2024.10.0` on a PC, copy
  them to `~/openAMP_build/out/libmetal` and `~/openAMP_build/out/open-amp`,
  and rerun the script. It skips the clone when those directories exist.
- The libraries are installed under `./out/sysroot/usr` only. Nothing is
  written to `/usr`, so no root is needed for steps 2 and 3.
- After changing the client sources, only step 3 has to be rerun. Run
  `make clean` first if you changed a header.
- `make install` copies the binary to `/usr/bin` (`sudo make install`).
- Build errors are the same as for the cross build; see the table in
  `BUILD_CROSS.md`, section 9. The two you are most likely to hit natively
  are `Could NOT find LibSysFS` (install `libsysfs-dev`) and
  `cmake not found` / `git not found`.

### 4. Run

Boot the CR52 through U-Boot first, then Linux. As root:

```sh
./rpmsg_v4h_client -s 5 -m hello
```

Expected:

```
channel 0 shared-memory contract:
  backend         uio "96600000.rpmsg-shm"
  resource table  0x96600000
  kick Linux->CR  0x96600500  (CR52 polls and clears)
  kick CR->Linux  0x96600504  (Linux polls and clears)
  vring 0         0x96610000  (CR52 -> Linux)
  vring 1         0x96620000  (Linux -> CR52)
  buffer pool     0x96630000 + 0x40000
virtio driver ready, payload limit 496 byte
waiting for the CR52 to announce "rpmsg-client-sample"...
endpoint bound: local 0x400, remote 0x1
sending 5 message(s) to "rpmsg-client-sample"
  reply 8 byte: "hello #0"
  reply 8 byte: "hello #1"
  reply 8 byte: "hello #2"
  reply 8 byte: "hello #3"
  reply 8 byte: "hello #4"
sent 5, received 5 frames / 40 byte, errors 0
<APP_END>
```

The CR52 console prints the mirror image of the contract block, so the two
logs can be diffed line by line.

---

## Options

```
-c <n>     channel index 0..2            (default 0)
-u <name>  UIO platform device name      (default 96600000.rpmsg-shm)
-M         map through /dev/mem instead of UIO
-n <name>  service name                  (default rpmsg-client-sample)
-a <addr>  local endpoint address        (default 0x400)
-s <n>     messages to send              (default 10)
-m <text>  message text                  (default "hello from linux")
-p <us>    poll period                   (default 100)
-w <ms>    wait for the CR52 endpoint    (default 10000)
-r <ms>    wait for each reply           (default 2000)
-i <ms>    gap between sends, 0 = none   (default 100)
-v         verbose
```

Channels other than 0 require an explicit `-u`, because the default name only
describes channel 0 and guessing one would hide a device-tree mistake.

### The `/dev/mem` fallback

`-M` maps the slice through `/dev/mem` with `O_SYNC` instead of a UIO device.
It exists so the link can be brought up before the device tree is changed. It
needs the window to sit outside System RAM — which the `reserved-memory`
`no-map` entry arranges — or `CONFIG_STRICT_DEVMEM` to be off.

---

## Restarting

The client clears the vdev status byte on exit, but it cannot reset the CR52
vring indices. **Restart the CR52 between runs.** Starting a second run
against a CR52 that is still in the middle of the previous session leaves the
available and used indices out of step, and the symptom is a link that looks
alive but delivers nothing.

---

## Latency

The CR52 `Virtio_Task` polls with `vTaskDelay(1)`; at
`configTICK_RATE_HZ = 1000` that is up to 1 ms per hop. With the default
`-p 100` on this side, a round trip is roughly 2 ms and the ceiling is near
1000 frames/s per direction. Fine for control traffic, not for bulk transfer.

---

## Troubleshooting

| Symptom | Where to look |
|---|---|
| `metal_device_open(...) failed` | The name must equal a directory in `/sys/bus/platform/devices/`. Check the DT node unit address and that `uio_pdrv_genirq` bound. |
| `UIO device maps 0x..., expected 0x...` | `reg` in the DT does not match the channel slice, or `-c` selects a different channel than the CR52 build's `RPMSG_MFIS_CH`. |
| `resource table version is 0` and friends | The CR52 has not run `R_VIRTIO_BE_Create()` yet, or it is on another channel. Boot the CR52 first. |
| `offset[0] is ..., layout mismatch` | A `rsc_table.h` from the RZ package leaked in, or the two sides use different open-amp majors. |
| `remoteproc_create_virtio failed` | A vring `da` outside the slice. Dump `+0x4C` and `+0x60` of the table and compare with `slice+0x10000` / `slice+0x20000`. |
| `no name-service announcement within ...` | The CR52 is still blocked in `rpmsg_virtio_wait_remote_ready()`, i.e. it never saw `DRIVER_OK`. Check that both sides agree on the slice, and read the CR52 heartbeat. |
| `no reply to message #0` | The CR52 is not seeing the kick. Read `slice+0x500` from Trace32 while the client runs; if it stays 1, the CR52 poll task is not running. |
| Replies are garbage | Cache attribute. The CR52 MPU region must be Normal non-cacheable and the Linux mapping uncached (`no-map` + UIO, or `O_SYNC`). |
| Works once, dead on the second run | Restart the CR52; see above. |

Useful dumps while the client is running:

```sh
devmem2 0x96600500 w        # kick Linux -> CR52
devmem2 0x96600504 w        # kick CR52  -> Linux
hexdump -C /dev/mem -s 0x96600000 -n 256    # resource table, needs permissive /dev/mem
```

---

## Reference

- CR52 side: `FreeRTOS/Demo/R-Car_Gen4_CR52/sample_apps/virtio_rpmsg/`
- Ported from: `meta-rz-multi-os/meta-rzg3l/recipes-example/rpmsg-sample`
- OpenAMP: <https://openamp.readthedocs.io/en/latest/openamp/overview.html>
- Design notes: `V4H_Linux_OpenAMP_RPMsg_Polling_Guide.md`,
  `Port_rz-rpmsg-sample_to_V4H_Polling.md`
