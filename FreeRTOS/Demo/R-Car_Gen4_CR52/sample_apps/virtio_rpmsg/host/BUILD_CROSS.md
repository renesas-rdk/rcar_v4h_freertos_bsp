<!-- cspell:disable -->
# Cross-compiling the V4H RPMsg client with the R-Car Yocto SDK

Target: `aarch64`, R-Car V4H (`r8a779g0`). Build host: any x86_64 Linux.

The SDK route is the one to use. The sysroot it ships is byte-compatible with
the rootfs on the board, so there is no glibc-version roulette and the
headers match the kernel the image was built with.

---

## 0. What the build actually needs

| Component | Why | Where it comes from |
|---|---|---|
| `aarch64-poky-linux-gcc` + sysroot | compile and link | Yocto SDK |
| `libmetal` v2024.10.0 | shared-memory + UIO abstraction | built by `scripts/build_deps.sh` |
| `open-amp` v2024.10.0 | virtio / rpmsg | built by `scripts/build_deps.sh` |
| `libsysfs` (`sysfsutils`) | **libmetal's Linux backend hard-requires it** | must be in the SDK sysroot |
| `cmake` ≥ 3.13, `git` | build the two libraries | host or SDK |

The version `v2024.10.0` is not a preference. It is the tag the CR52 firmware
pins in `FreeRTOS/Demo/R-Car_Gen4_CR52/libraries/{libmetal,openamp}/CMakeLists.txt`.
A different major version changes the resource-table handling and the
`VIRTIO_DEV_*` API, and the link fails in ways that look like a memory-map bug.

> **The `sysfsutils` trap.** `libmetal/cmake/depends.cmake` calls
> `find_package(LibSysFS REQUIRED)` for `CMAKE_SYSTEM_NAME == Linux`. A stock
> R-Car SDK usually does not carry it, and the failure message
> (`Could NOT find LibSysFS`) does not say what to install. Section 2 fixes
> this at SDK-generation time; section 6 has a workaround if you cannot
> regenerate the SDK.

---

## 1. Get the SDK

### You already have the installer

Something like
`poky-glibc-x86_64-core-image-weston-armv8a-r8a779g0-toolchain-<ver>.sh`.
Skip to section 3.

### You need to generate it from the BSP

On the machine that builds the R-Car image:

```sh
cd <bsp>/build
source poky/oe-init-build-env            # or the BSP's own setup script
bitbake core-image-weston -c populate_sdk
```

The installer lands in `tmp/deploy/sdk/`.

Use the same image recipe your board actually runs. If the board runs
`core-image-minimal`, generate the SDK from that; a sysroot from a different
image can carry a different glibc.

---

## 2. Make sure the SDK carries `sysfsutils`

Before running `populate_sdk`, add to `build/conf/local.conf`:

```
# libmetal's Linux backend links against libsysfs
TOOLCHAIN_TARGET_TASK:append = " sysfsutils-dev sysfsutils-staticdev"

# only if your SDK has no cmake yet
TOOLCHAIN_HOST_TASK:append = " nativesdk-cmake"
```

On an older BSP using the pre-override syntax, write
`TOOLCHAIN_TARGET_TASK_append = " sysfsutils-dev sysfsutils-staticdev"` instead.

Then regenerate:

```sh
bitbake core-image-weston -c populate_sdk
```

`sysfsutils-staticdev` is only needed because `build_deps.sh` links libmetal
statically by default. If you prefer shared libraries, drop it and see
section 7.

The board itself also needs the runtime library at that point — add
`IMAGE_INSTALL:append = " sysfsutils"` to the image if you go the shared route.

---

## 3. Install the SDK

```sh
chmod +x poky-glibc-x86_64-core-image-weston-armv8a-r8a779g0-toolchain-<ver>.sh
./poky-glibc-x86_64-core-image-weston-armv8a-r8a779g0-toolchain-<ver>.sh -d $HOME/v4h-sdk
```

`-d` picks the install directory; without it the installer defaults to
`/opt/poky/<ver>` and wants root.

---

## 4. Enter the SDK environment

```sh
. $HOME/v4h-sdk/environment-setup-aarch64-poky-linux
```

Verify — if any of these is wrong, nothing after it will work:

```sh
echo "$CC"
# aarch64-poky-linux-gcc -mcpu=cortex-a76 ... --sysroot=.../aarch64-poky-linux

echo "$SDKTARGETSYSROOT"
echo "$OECORE_NATIVE_SYSROOT"

$CC --version | head -1
ls "$SDKTARGETSYSROOT/usr/include/sysfs/libsysfs.h"   # must exist, see section 2
```

Everything below must run in **this same shell**. Opening a new terminal
means sourcing the environment again.

---

## 5. Build

Copy the `host/` directory to the Linux build machine — it is self-contained,
nothing else from the FreeRTOS repo is needed:

```sh
scp -r host/ user@buildhost:~/rpmsg-v4h/
```

Then:

```sh
cd ~/rpmsg-v4h
./scripts/build_deps.sh                  # detects the SDK via OECORE_NATIVE_SYSROOT
make PREFIX=$PWD/out/sysroot/usr
```

`build_deps.sh` clones both libraries at the pinned tag, builds them with the
SDK's `OEToolchainConfig.cmake` and installs them under
`out/sysroot/usr`. It does **not** write into the SDK sysroot.

Expected tail:

```
installed into /home/user/rpmsg-v4h/out/sysroot/usr
libmetal: /home/user/rpmsg-v4h/out/sysroot/usr/lib/libmetal.a

now run:  make PREFIX=/home/user/rpmsg-v4h/out/sysroot/usr
```

Do **not** pass `SYSROOT=` when using the SDK. The SDK's `$CC` already carries
`--sysroot`; a second one shadows it and the link picks up host libraries.

### Check what came out

```sh
file rpmsg_v4h_client
# ELF 64-bit LSB pie executable, ARM aarch64, dynamically linked, ...

# Which shared libraries the target must provide
aarch64-poky-linux-readelf -d rpmsg_v4h_client | grep NEEDED
# with the default static build: only libc.so.6 (and libsysfs/librt/pthread
# folded in, depending on your glibc)

# Highest glibc symbol version required; must be <= what the board has
aarch64-poky-linux-readelf -V rpmsg_v4h_client | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -3
```

On the board, compare with:

```sh
ldd --version | head -1
```

If the binary needs a newer `GLIBC_2.xx` than the board has, the SDK was
generated from a different image than the one running. Go back to section 1.

---

## 6. If you cannot regenerate the SDK

Build `sysfsutils` by hand into the same staging prefix, then rerun:

```sh
. $HOME/v4h-sdk/environment-setup-aarch64-poky-linux
cd ~/rpmsg-v4h/out
git clone https://github.com/linux-ras/sysfsutils.git
cd sysfsutils && ./autogen.sh 2>/dev/null || autoreconf -fi
./configure --host=aarch64-poky-linux --prefix=$PWD/../sysroot/usr
make -j"$(nproc)" && make install
cd ~/rpmsg-v4h
CMAKE_PREFIX_PATH=$PWD/out/sysroot/usr ./scripts/build_deps.sh
```

Cleaner alternative, if you own the BSP: write a bitbake recipe for this
sample and let Yocto resolve `DEPENDS = "libmetal open-amp"` for you. The RZ
package has a template at
`meta-rz-multi-os/meta-rzg3l/recipes-example/rpmsg-sample/rpmsg-sample_0.1.bb`.
Ask and I will write the recipe and layer for this client.

---

## 7. Shared instead of static

Static is the default so one `scp` is enough. For shared libraries:

```sh
SHARED=1 ./scripts/build_deps.sh
make PREFIX=$PWD/out/sysroot/usr
```

Then ship the `.so` files too and tell the loader where they are:

```sh
scp out/sysroot/usr/lib/lib{metal,open_amp}.so* root@<board>:/usr/lib/
ssh root@<board> ldconfig
```

The board also needs `libsysfs.so` at that point (`IMAGE_INSTALL:append = " sysfsutils"`).

---

## 8. Deploy and run

```sh
scp rpmsg_v4h_client root@<board>:/usr/bin/
scp scripts/check_target.sh root@<board>:/root/
```

On the board, with the CR52 already booted:

```sh
/root/check_target.sh          # survey first
rpmsg_v4h_client -v -s 5 -m hello
```

`README.md` has the expected output and the troubleshooting table for the
link itself.

---

## 9. Build problems

| Message | Cause and fix |
|---|---|
| `Could NOT find LibSysFS` | `sysfsutils-dev` is not in the SDK sysroot. Section 2, or section 6. |
| `OEToolchainConfig.cmake not found` | SDK built without cmake. `TOOLCHAIN_HOST_TASK:append = " nativesdk-cmake"`, or install cmake on the host and let `build_deps.sh` fall back to `CROSS_COMPILE` mode. |
| `Could NOT find Libmetal` while building open-amp | `build_deps.sh` passes `LIBMETAL_INCLUDE_DIR`/`LIBMETAL_LIB` explicitly, so this means the libmetal install step produced nothing. Check `out/build-libmetal`. |
| `undefined reference to sysfs_open_attribute` | Linking libmetal statically without `-lsysfs`. The Makefile adds it via `SYS_LIBS`; if you overrode that, put it back. |
| `cannot find -lrt` | glibc ≥ 2.34 folded librt into libc and your sysroot has no stub. Build with `make SYS_LIBS="-lsysfs -lpthread"`. |
| `skipping incompatible .../libmetal.a` | Host libmetal picked up instead of the cross one. You passed `SYSROOT=` together with the SDK, or forgot `PREFIX=`. |
| `_Static_assert ... resource table size differs` | A mismatched open-amp. Check `out/open-amp` is on `v2024.10.0`: `git -C out/open-amp describe --tags`. |
| `GLIBC_2.xx not found` on the board | SDK generated from a different image than the one running. Section 1. |
| `error while loading shared libraries: libmetal.so` | You built with `SHARED=1` but did not copy the `.so`. Section 7, or rebuild static. |

---

## 10. One-shot recap

```sh
# once, on the BSP machine
echo 'TOOLCHAIN_TARGET_TASK:append = " sysfsutils-dev sysfsutils-staticdev"' >> conf/local.conf
bitbake core-image-weston -c populate_sdk
./tmp/deploy/sdk/poky-glibc-x86_64-*-toolchain-*.sh -d $HOME/v4h-sdk

# every session
. $HOME/v4h-sdk/environment-setup-aarch64-poky-linux
cd ~/rpmsg-v4h
./scripts/build_deps.sh
make PREFIX=$PWD/out/sysroot/usr
scp rpmsg_v4h_client root@<board>:/usr/bin/
```
