<!-- cspell:disable -->
# RPMsg samples on the VirtIO BSP driver

Two RPMsg samples sharing the BSP VirtIO driver (`drivers/virtio`). Both talk
to it only through the `R_VIRTIO_*` API from `include/virtio/r_virtio.h`, so
neither carries a private copy of the OpenAMP port layer.

| Target | Link | Peer needed |
|---|---|---|
| `virtio_rpmsg_echo` | CR52 back end <-> Linux front end | Linux + `host/` userspace client |
| `virtio_rpmsg` | CR52 front end <-> CR52 back end, same core | none |

`virtio_rpmsg` needs no Linux peer, so it is the one to run first: it proves
the memory map, the vrings, the buffer pool and the kick flags before the
Cortex-A side is up. `virtio_rpmsg_echo` then takes the same driver across the real
CR52 <-> Linux boundary.

**Notification is shared-memory polling only.** MFIS is never initialised.
`virtio_rpmsg_echo` overrides `R_VIRTIO_UseMfis()` to return 0; `virtio_rpmsg` relies
on the weak default in `r_virtio.c`, which also returns 0. MFIS could not work
for `virtio_rpmsg` in any case, because it only signals CR -> CA, never
CR -> CR.

## Build (CR52)

```sh
cd FreeRTOS/Demo/R-Car_Gen4_CR52/
mkdir build && cd build
cmake -G "Unix Makefiles" \
  -DCMAKE_TOOLCHAIN_FILE=toolchain_arm_none_eabi.cmake \
  -DBOARD=<TARGET_PLATFORM> \
  -DENABLE_OPENAMP=1 \
  -DUART_ID=1 \
  -DCACHE=1 \
  -DRAM_REGION=1 \
  ..
make <virtio_rpmsg_echo> or <virtio_rpmsg>
```

The two targets are independent executables, each produced as `.elf`, `.bin`
and `.srec`:

```
sample_apps/virtio_rpmsg/virtio_rpmsg_echo.{elf,bin,srec}
sample_apps/virtio_rpmsg/virtio_rpmsg.{elf,bin,srec}
```

`-DENABLE_OPENAMP=1` is mandatory; `-DBSP_STARTUP_DELAY_MS=20000` is needed for virtio_rpmsg_echo sample to avoid conflict with Linux OS.

| Option | Default | Meaning |
|---|---|---|
| `-DRPMSG_MFIS_CH=<0\|1\|2>` | `0` | Channel index, selects the resource-table slice |
| `-DRPMSG_TRACE=<0\|1>` | `0` | Print the BSP VirtIO driver start-up trace |

`RPMSG_MFIS_CH` is named after the BSP API (`e_mfis_channel_t`) for
consistency. It only picks which 1 MiB shared-memory slice is used; no MFIS
hardware is touched in polling mode. Both targets honour it: `virtio_rpmsg`
passes it to `get_resource_table()`, `R_VIRTIO_FE_Create()` and
`R_VIRTIO_BE_Create()` alike, so its two tasks always meet on the same slice.


## virtio_rpmsg — on-chip front end <-> back end

Two FreeRTOS tasks on the same Cortex-R52, both on the channel selected by
`RPMSG_MFIS_CH`, exchanging data through that channel's shared-RAM slice. The
back-end task creates the VirtIO device, the front-end task creates the VirtIO
driver and sends 100 messages; each side prints what it receives.

No Linux involvement, so a failure is unambiguous: it is the memory map, the
vrings or the kick flags.

Expected console output:

```
RPMSG BACKEND
R_VIRTIO_BE_Create
RPMSG FRONTEND
R_VIRTIO_FE_Create
FE R_VIRTIO_CreateEP success
BE R_VIRTIO_CreateEP success
<---------- APP START ---------->
FE rpmsg_send
BE Incoming msg: hello this is FE RPmsg id 0
BE Incoming msg: hello this is FE RPmsg id 1
...
BE Incoming msg: hello this is FE RPmsg id 99
FE finished to send 100 msg for BE
<----------- APP END ----------->
```

### Why the start-up order works

Not obvious, and worth knowing before changing the delays:

1. `R_VIRTIO_BE_Create()` calls `init_resource_table()`, which materialises
   the resource table in the slice. The front end only reads that table, so it
   must not run first. The back-end task waits 1000 ticks, the front-end task
   5000, which is what orders them.
2. `rpmsg_init_vdev()` then parks the back end in
   `rpmsg_virtio_wait_remote_ready()` until the driver side sets
   `VIRTIO_CONFIG_STATUS_DRIVER_OK`. That wait yields through
   `metal_cpu_yield()` -> `vTaskDelay(1)`, which moves the back-end task to
   the Blocked list and lets the equal-priority front-end task run.
   `configUSE_TIME_SLICING` is `0` in this BSP, so a busy-wait here would
   deadlock instead.
3. `R_VIRTIO_FE_Create()` sets `DRIVER_OK` and releases the back end.

Both sides announce the same service name, and each binds on the peer's
name-service announcement, so the order of endpoint creation does not matter.

### Known limitations

- `rpmsg_send()` return values are not checked in the 100-message loop, and
  the inter-message delay is commented out, so frames are dropped silently
  once the vring fills.

## virtio_rpmsg_echo — CR52 <-> Linux

The CR52 takes the VirtIO **device** role (back end) and Linux takes the
**driver** role (front end), which is what the Linux remoteproc framework
expects. Every frame Linux sends is **printed on the CR52 console and returned
byte for byte**, so a single run proves the receive path, the shared-memory
contract and the transmit path at once.

### Linux host client

`host/` holds a self-contained Linux userspace client: it links open-amp and
libmetal directly, maps this shared window and takes the VirtIO **driver**
role, so no kernel remoteproc or rpmsg driver is involved. That is what makes
the polling kick protocol below usable at all — the kernel RPMsg stack is
driven by an interrupt kick, which this board does not wire up.

See `host/README.md` for the device tree, the build and the troubleshooting
table. In short:

```sh
cd host
./scripts/check_target.sh          # survey the target
./scripts/build_deps.sh            # open-amp + libmetal v2024.10.0
make SYSROOT=$PWD/out/sysroot
```

`-c` must select the same channel the CR52 was built with
(`-DRPMSG_MFIS_CH`), because the channel index picks the shared-memory slice
on both sides.

### Running it

On Linux, after the CR52 has booted and announced the service:

```sh
./rpmsg_v4h_client -s 5 -m "hello"
```

CR52 console:

```
[echo] openamp  <ver> (<maj>.<min>.<patch>)
[echo] libmetal <ver> (<maj>.<min>.<patch>)
[echo] channel 0 shared-memory contract:
[echo]   resource table  0x96600000
[echo]   kick Linux->CR  0x96600500  (CR52 polls and clears)
[echo]   kick CR->Linux  0x96600504  (Linux polls and clears)
[echo]   vring 0         0x96610000
[echo]   vring 1         0x96620000
[echo]   buffer pool     0x96630000 + 0x40000
[echo] waiting for Linux remoteproc... 0 s
[echo] waiting for Linux remoteproc... 2 s
[echo] endpoint "rpmsg-client-sample" created
[echo] tx buffer 496 byte, rx buffer 496 byte
[echo] ready, printing and echoing every frame from the host
[echo] #1 from 0x400, 8 byte: "hello #0"
[echo] #2 from 0x400, 8 byte: "hello #1"
[echo] #3 from 0x400, 8 byte: "hello #2"
[echo] #4 from 0x400, 8 byte: "hello #3"
[echo] #5 from 0x400, 8 byte: "hello #4"
[echo] total rx 5 frames / 40 byte, tx 5 frames, errors 0
```

Linux console:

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
endpoint bound: local 0x400, remote 0x400
sending 10 message(s) to "rpmsg-client-sample"
  reply 19 byte: "hello from linux #0"
  reply 19 byte: "hello from linux #1"
  reply 19 byte: "hello from linux #2"
  reply 19 byte: "hello from linux #3"
  reply 19 byte: "hello from linux #4"
  reply 19 byte: "hello from linux #5"
  reply 19 byte: "hello from linux #6"
  reply 19 byte: "hello from linux #7"
  reply 19 byte: "hello from linux #8"
  reply 19 byte: "hello from linux #9"
sent 10, received 10 frames / 190 byte, errors 0
```

`sent n, received n` with matching payloads means both directions work.
`received 0` means the CR52 is not getting the frames at all, or its replies
are not reaching Linux — check the kick flags first.

The application ends with `<APP_END>`, the marker the other samples in this
tree use so an automated test harness can tell that it has finished rather
than hung.

### Implementation notes

**Start-up order is dictated by OpenAMP.** `rpmsg_init_vdev()` on the device
side calls `rpmsg_virtio_wait_remote_ready()`, which spins until the driver
side sets `VIRTIO_CONFIG_STATUS_DRIVER_OK` in the resource table, so
`R_VIRTIO_BE_Create()` does not return until Linux has probed the remoteproc
device. The CR52 may boot long before Linux; a heartbeat task prints an
elapsed count every 2 s so the wait does not look like a hang. Once the link
is up that task deletes itself and the echo task prints totals every 5 s, but
only when the receive count has changed.

**Replies are sent from inside the receive callback on purpose.** On the device
side `rpmsg_send()` fails with `RPMSG_ERR_ADDR` until `ept->dest_addr` is
known, and the Linux rpmsg bus sends no name-service announcement back to the
remote: the address is only filled in from the first inbound frame, in
`rpmsg_virtio_rx_callback()`. Inside the callback that has already happened,
so the CR52 never has to wait for a handshake it cannot drive. A sample that
wanted to transmit first would have to block until Linux spoke once.
`virtio_rpmsg` does not hit this, because there both ends send a name-service
announcement.

**Payloads are sanitised before printing.** They are arbitrary bytes from the
host: no terminator, possibly control characters. The sample clamps the
length, copies, replaces anything outside printable ASCII with `.` and
terminates before handing the buffer to `%s`.

**Transmit is bounded.** `send_frame()` uses `rpmsg_trysend()` in a retry loop
with a 1 s cap rather than `rpmsg_send()`, which spins without any upper bound
when the buffer pool is exhausted. Blocking in the callback would stall the
poll task that feeds every endpoint on this VirtIO instance.

**Heap.** `xTaskCreate()` takes the TCB and stack from the newlib heap bounded
by `_HEAP_SIZE` (1 MiB) in the linker script, so it can fail; both calls are
checked and report through `printf_raw()`, because newlib's `printf()` would
itself need the heap that just ran out. Measured demand is roughly 25 KB,
including the ~4.2 KB of virtqueues and the 10 KB stack of the BSP
`Virtio_Task`.

## Polling mode

`rcar_proc_init()` skips `mfis_init()` when `R_VIRTIO_UseMfis()` returns 0, so
no MFIS interrupt is registered and `rcar_proc_notify()` signals the peer by
writing a flag in shared memory instead of touching an MFIS register.

### Kick flag protocol

Two 32-bit words live in the channel's resource-table page:

| Address | Direction | Written by | Polled and cleared by |
|---|---|---|---|
| `slice_base + 0x500` | peer -> CR52 back end | peer | `platform_poll()` |
| `slice_base + 0x504` | CR52 back end -> peer | `rcar_proc_notify()` | peer |

The front-end side of the driver uses the mirror image: it polls `+0x504` and
writes `+0x500`. Encoding, identical in both directions:

- bit 0 — kick pending; the reader clears the whole word after calling into
  the VirtIO layer
- bits 15:1 — notify id; `RSC_NOTIFY_ID_ANY` is accepted by both ends

`slice_base` is the channel's resource-table address. The back end clears both
words once during `R_VIRTIO_BE_Create()`. `virtio_rpmsg_echo` prints the exact
addresses on start-up, before contacting the peer, so the layout reaches the
console even if Linux never comes up.

**For `virtio_rpmsg_echo` this is the part the Linux side has to match.** A stock
remoteproc driver kicks through a mailbox, not through these words, which is
why the kernel RPMsg stack cannot drive this link unmodified. `host/`
implements the mirror of the table above in userspace instead:
`v4h_rproc_notify()` writes `+0x500` and `v4h_rproc_poll()` polls and clears
`+0x504`. `virtio_rpmsg` drives both halves itself, so it needs no peer at
all.

### Cost of polling

The BSP `Virtio_Task` polls with `vTaskDelay(1)` between iterations. At
`configTICK_RATE_HZ = 1000` that is up to **1 ms of added latency per hop**,
so roughly 2 ms per round trip, and a ceiling near 1000 frames/s per
direction. Fine for control traffic, not for bulk transfer. The period lives
in `drivers/virtio/r_virtio.c` and is not configurable from the application.

## Memory layout

Every address is derived from the channel slice base, placed by
`common/linker/lscript_common.ld` and described in
`common/include/v4h/device_memory_map.h`:

```
ch0 0x96600000   ch1 0x96700000   ch2 0x96800000
  + 0x00000   resource table
  + 0x00500   kick flags
  + 0x10000   vring 0
  + 0x20000   vring 1
  + 0x30000   RPMsg buffer pool, 0x40000 byte
```

Both samples derive their offsets from these constants. Do not hardcode them:
the pool is `0x40000` byte, so any base below `slice + 0x30000` overlaps
vring 1 at `slice + 0x20000`, and the link goes silent with no diagnostic.

The `.resource_table*` sections are stripped from `.bin` and `.srec` by
`convert_bin_to_srec()` (FlashWriter cannot load to SDRAM). The table is
materialised at run time by `init_resource_table()`, which the back end calls
from inside `R_VIRTIO_BE_Create()`.

Usable RPMsg payload is **496 byte**: `RPMSG_BUFFER_SIZE` (512) minus
`sizeof(struct rpmsg_hdr)` (16). `virtio_rpmsg_echo` reports the run-time values from
`rpmsg_get_tx_buffer_size()` and `rpmsg_get_rx_buffer_size()` on start-up.

## Files

| File | Contents |
|---|---|
| `CMakeLists.txt` | Declares both targets, validates `ENABLE_OPENAMP` and the channel index |
| `virtio_rpmsg_echo.c` | CR52 <-> Linux: driver hooks, endpoint, tasks, entry point |
| `virtio_rpmsg.c` | On-chip front end <-> back end |
| `host/` | Self-contained Linux userspace OpenAMP client; see `host/README.md` |

## Reference

- OpenAMP: https://openamp.readthedocs.io/en/latest/openamp/overview.html
- Linux RPMsg: https://docs.kernel.org/staging/rpmsg.html
- Linux remoteproc: https://docs.kernel.org/staging/remoteproc.html
- Linux sample: https://github.com/renesas-rcar/linux-bsp/tree/v6.1.102/rcar-5.2.0.rc11_vpf.rc15/samples/rpmsg
