<!-- cspell:disable -->
## RPMsg sample application (OpenAMP reference port)

These are the OpenAMP reference RPMsg samples, kept as close to the upstream
`open-amp/apps/` layout as possible: each application carries **its own**
platform and remoteproc port rather than using the BSP VirtIO driver.

```
platform_info.h / platform_info_common.h   upstream platform API
platform_rcar.c                            platform_init / create_rpmsg_vdev / poll
remoteproc_rcar.c                          rcar_r_a_proc_ops (init/remove/mmap/notify)
rsc_table.c / rsc_table.h                  resource table for the Linux host
rpmsg-echo.c                               echo server, the canonical sample
rpmsg-perf.c                               throughput variant
rpmsg_multi_task.c                         echo plus a second task
rpmsg_echo_aiacc.c                         AI-ACC variant, not built (see below)
```

For the variant built on the shared BSP VirtIO driver (`drivers/virtio`,
`R_VIRTIO_*` API), see [`../virtio_rpmsg`](../virtio_rpmsg/Readme.md). That one
supports both VirtIO roles, multiple channels from a single binary and
shared-memory kick flags. This directory exists to stay recognisable against
upstream OpenAMP.

## Recommendation
`sample_apps/rpmsg_sample` is just example project compatible with upstream `open-amp/apps/`. For official support, please use BSP VirtIO driver together with OpenAMP library. The VirtIO RPmsg sample project can be found in [`../virtio_rpmsg`](../virtio_rpmsg/Readme.md)

### How to build

Please refer to the project [Readme.md](../../Readme.md). Make sure
`-DENABLE_OPENAMP=1` is in your CMake configuration command, then:

```sh
make <Target>
```

Targets, one executable per MFIS channel because the resource table is placed
by a per-channel linker script:

| Target | Source | Channel | Slice |
|---|---|---|---|
| `rpmsg_mfis0_cluster0_core0` | `rpmsg-echo.c` | 0 | `0x96600000` |
| `rpmsg_perf_mfis0_cluster0_core0` | `rpmsg-perf.c` | 0 | `0x96600000` |
| `rpmsg_mfis1_cluster0_core1` | `rpmsg-echo.c` | 1 | `0x96700000` |
| `rpmsg_perf_mfis1_cluster0_core1` | `rpmsg-perf.c` | 1 | `0x96700000` |
| `rpmsg_multi_task` | `rpmsg_multi_task.c` | 0 | `0x96600000` |

Pass `-DMFIS_CHAN=<n>` with `-DRAM_REGION=<1|2>` to build a single channel
instead of the default pair.

### Reference documents

OpenAMP User Manual: https://openamp.readthedocs.io/en/latest/openamp/overview.html

Linux RPMsg and Remote Processor documentation:
- https://docs.kernel.org/staging/rpmsg.html
- https://docs.kernel.org/staging/remoteproc.html

Linux RPMsg sample application: https://github.com/renesas-rcar/linux-bsp/tree/v6.1.102/rcar-5.2.0.rc11_vpf.rc15/samples/rpmsg
