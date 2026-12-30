/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file  virtio_rpmsg_echo.c
 * @brief RPMsg echo server: CR52/FreeRTOS back end <-> Linux/Cortex-A front end.
 *
 * Built on the BSP VirtIO driver (drivers/virtio) and talking to it only
 * through the R_VIRTIO_* API from include/virtio/r_virtio.h, so no private
 * copy of the OpenAMP port layer is needed.
 *
 * The CR52 takes the VirtIO *device* role (back end): Linux owns the buffer
 * pool and drives the vrings, the CR52 answers.  Every frame received on the
 * endpoint is both printed on the console and returned byte for byte, so one
 * run proves the receive path, the shared-memory contract and the transmit
 * path at once.
 *
 * Start-up order is dictated by OpenAMP: rpmsg_init_vdev() on the device side
 * calls rpmsg_virtio_wait_remote_ready(), which spins until the driver side
 * sets VIRTIO_CONFIG_STATUS_DRIVER_OK in the resource table.
 * R_VIRTIO_BE_Create() therefore does not return until Linux has probed the
 * remoteproc device.  The CR52 may boot long before Linux; the heartbeat task
 * below makes that visible on the console instead of looking like a hang.
 *
 * Replies are sent from inside the receive callback on purpose.  On the device
 * side rpmsg_send() fails with RPMSG_ERR_ADDR until ept->dest_addr is known,
 * and the Linux rpmsg bus sends no name-service announcement back to the
 * remote: the address is only filled in from the first inbound frame.  Inside
 * the callback that has already happened, so the CR52 never has to wait for a
 * handshake it cannot drive.
 *
 * Target: R-Car, Arm Cortex-R52, arm-none-eabi-gcc, FreeRTOS V11.1.0
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include <openamp/open_amp.h>
#include <openamp/version.h>
#include <metal/version.h>

#include "interrupts.h"
#include "pfc/r_pfc_api.h"
#include "device_tree.h"

#include "device_memory_map.h"
#include "rsc_table.h"
#include "virtio/r_virtio.h"

/***********************************************************************************************************************
 * Kick flag protocol
 *
 * This sample runs the BSP VirtIO driver in shared-memory polling mode:
 * R_VIRTIO_UseMfis() below returns 0, so rcar_proc_init() never calls
 * mfis_init() and no MFIS interrupt is registered.  Peers signal each other
 * through two 32-bit words in the channel's resource-table page instead.
 *
 *   slice_base + 0x500   Linux -> CR52   written by Linux, polled and
 *                                        cleared by platform_poll()
 *   slice_base + 0x504   CR52 -> Linux   written by rcar_proc_notify(),
 *                                        must be polled and cleared by Linux
 *
 * Encoding, identical in both directions:
 *
 *   bit 0        kick pending; the reader clears the whole word once it has
 *                called into the VirtIO layer
 *   bits 15:1    notify id, RSC_NOTIFY_ID_ANY is accepted by both ends
 *
 * slice_base is the channel's resource-table address, 0x96600000 for channel
 * 0.  The back end clears both words once during R_VIRTIO_BE_Create().
 *
 * Polling period is the vTaskDelay(1) inside the BSP Virtio_Task, so one tick
 * at configTICK_RATE_HZ = 1000, i.e. up to 1 ms of added latency per hop.
 **********************************************************************************************************************/

/** Offset of the Linux -> CR52 kick flag from the slice base [byte]. */
#define KICK_FLAG_RX_OFFSET         (0x500U)

/** Offset of the CR52 -> Linux kick flag from the slice base [byte]. */
#define KICK_FLAG_TX_OFFSET         (0x504U)

/***********************************************************************************************************************
 * Macro definitions
 **********************************************************************************************************************/

/** Service name announced over the RPMsg name service.
 *  Must match the name the Linux side binds to. */
#define RPMSG_SERVICE_NAME          "rpmsg-client-sample"

/** Magic word the Linux client may send to ask the remote to tear down. */
#define RPMSG_SHUTDOWN_MSG          (0xEF56A55AUL)

/** RPMSG_BUFFER_SIZE (512) minus sizeof(struct rpmsg_hdr) (16) [byte]. */
#define RPMSG_MAX_PAYLOAD           (496U)

/** Set to 1 from CMake to print the BSP VirtIO driver start-up trace. */
#ifndef RPMSG_APP_TRACE
#define RPMSG_APP_TRACE             (0)
#endif

#ifndef RPMSG_APP_MFIS_CH
#define RPMSG_APP_MFIS_CH           (0)
#endif

/** Bound for a transmit that has to wait for a free buffer [ms]. */
#define SEND_TIMEOUT_MS             (1000U)

/** Retry period while waiting for a free transmit buffer [ms]. */
#define SEND_RETRY_PERIOD_MS        (1U)

/** Console summary period once the link is up [ms]. */
#define STATS_PERIOD_MS             (5000U)

/** Heartbeat period while waiting for Linux to come up [ms]. */
#define HEARTBEAT_PERIOD_MS         (2000U)

/** Printable ASCII range used when sanitising a payload for the console. */
#define ASCII_PRINTABLE_FIRST       (0x20U)
#define ASCII_PRINTABLE_LAST        (0x7EU)

#define ECHO_TASK_PRIORITY          (tskIDLE_PRIORITY + 2)
#define HEARTBEAT_TASK_PRIORITY     (tskIDLE_PRIORITY + 1)

#define ECHO_TASK_STACK_WORDS       (configMINIMAL_STACK_SIZE * 4U)
#define HEARTBEAT_TASK_STACK_WORDS  (configMINIMAL_STACK_SIZE)

/** Logging helper.  printf() is the FreeRTOS-aware console wrapper, so it
 *  must never be called from an ISR. */
#define LOG(...)                    (void)printf(__VA_ARGS__)

/** Unbuffered console write, defined in drivers/serial/serial.c.  Needs
 *  neither the heap nor the scheduler, so it is the only safe choice on
 *  out-of-memory paths: newlib's printf allocates a BUFSIZ stdio buffer on
 *  first use per task, which is exactly what fails when the heap is gone. */
int printf_raw(const char *format, ...);
#define LOG_RAW(...)                (void)printf_raw(__VA_ARGS__)

/***********************************************************************************************************************
 * Private global variables
 **********************************************************************************************************************/

/** Endpoint lives for the whole run, so keep it out of the FreeRTOS heap. */
static st_virtio_endpoint_t s_endpoint;

/** Traffic counters.  Written by the endpoint callback in the BSP Virtio_Task
 *  and read by the echo task.  Every field is a naturally aligned 32-bit word,
 *  so reads and writes are atomic on Cortex-R52 and no mutex is needed for
 *  the statistics use case. */
static volatile uint32_t s_rx_frames;
static volatile uint32_t s_rx_bytes;
static volatile uint32_t s_tx_frames;
static volatile uint32_t s_tx_errors;

/** Sanitised copy of the payload.  Only ever touched by the endpoint
 *  callback, which the BSP serialises in one Virtio_Task, so no lock is
 *  needed.  Static rather than on the stack: 497 byte is a lot to add to
 *  the task that runs this callback. */
static char s_text[RPMSG_MAX_PAYLOAD + 1U];

/** Set by the endpoint callbacks, polled by the echo task. */
static volatile bool s_shutdown_req = false;

/** Set by the echo task once R_VIRTIO_BE_Create() has returned. */
static volatile bool s_link_up = false;

/***********************************************************************************************************************
 * Private function prototypes
 **********************************************************************************************************************/

static void setup_hardware(void);
static void print_versions(void);
static void print_memory_map(e_mfis_channel_t mfis_ch);
static int  send_frame(st_virtio_endpoint_t *p_ept, const void *p_data,
                       uint32_t len, uint32_t timeout_ms);
static void print_payload(const void *p_data, size_t len, uint32_t src);
static int  rpmsg_endpoint_cb(st_virtio_endpoint_t *p_ept, void *p_data,
                              size_t len, uint32_t src, void *p_priv);
static void rpmsg_service_unbind(st_virtio_endpoint_t *p_ept);
static void echo_task(void *pvParameters);
static void heartbeat_task(void *pvParameters);

/***********************************************************************************************************************
 * BSP VirtIO driver hooks
 **********************************************************************************************************************/

/**
 * @brief  Select the notification backend used by the BSP VirtIO driver.
 * @retval 0  Always: poll the shared-memory kick flags, never use MFIS.
 * @note   Overrides the weak default in drivers/virtio/r_virtio.c.  See the
 *         "Kick flag protocol" block above for what the Linux side must do.
 */
int R_VIRTIO_UseMfis(void)
{
    return 0;
}

#if (RPMSG_APP_TRACE != 0)
/**
 * @brief  Print the BSP VirtIO driver start-up trace.
 * @param  message  Trace string supplied by the driver
 * @note   Overrides the weak no-op in drivers/virtio/r_virtio.c.  Enabled
 *         with -DRPMSG_TRACE=1; useful when bring-up stalls inside
 *         R_VIRTIO_BE_Create().
 */
void R_VIRTIO_DebugTrace(const char *message)
{
    LOG("[virtio] %s\r\n", message);
}
#endif /* RPMSG_APP_TRACE */

/***********************************************************************************************************************
 * Helpers
 **********************************************************************************************************************/

/**
 * @brief  Bring up the minimum hardware this sample needs.
 * @note   Disables interrupts, installs the GIC vector table and applies the
 *         board pin-function configuration.  Interrupts are re-enabled by
 *         vTaskStartScheduler().
 */
static void setup_hardware(void)
{
    /* Ensure no interrupts execute while the scheduler is in an inconsistent
     * state.  Interrupts are automatically enabled when the scheduler is
     * started. */
    portDISABLE_INTERRUPTS();

    Irq_Setup();

    (void)pfcInitModules(getModuleConfigs());
}

/**
 * @brief  Print the OpenAMP and libmetal versions linked into this image.
 */
static void print_versions(void)
{
    LOG("\r\n[echo] openamp  %s (%d.%d.%d)\r\n",
        openamp_version(), openamp_version_major(),
        openamp_version_minor(), openamp_version_patch());
    LOG("[echo] libmetal %s (%d.%d.%d)\r\n",
        metal_ver(), metal_ver_major(),
        metal_ver_minor(), metal_ver_patch());
}

/**
 * @brief  Print the shared-memory addresses the Linux side has to match.
 * @param  mfis_ch  Channel whose slice is reported
 * @note   Called before R_VIRTIO_BE_Create() so the layout reaches the console
 *         even if the peer never comes up.  A missing slice is reported rather
 *         than silently skipped.
 */
static void print_memory_map(e_mfis_channel_t mfis_ch)
{
    const uintptr_t slice = (uintptr_t)get_resource_table((uint8_t)mfis_ch, NULL);

    if (slice == 0U)
    {
        LOG("[echo] channel %d has no resource-table slice\r\n", (int)mfis_ch);
        return;
    }

    LOG("[echo] channel %d shared-memory contract:\r\n", (int)mfis_ch);
    LOG("[echo]   resource table  0x%08lx\r\n", (unsigned long)slice);
    LOG("[echo]   kick Linux->CR  0x%08lx  (CR52 polls and clears)\r\n",
        (unsigned long)(slice + KICK_FLAG_RX_OFFSET));
    LOG("[echo]   kick CR->Linux  0x%08lx  (Linux polls and clears)\r\n",
        (unsigned long)(slice + KICK_FLAG_TX_OFFSET));
    LOG("[echo]   vring 0         0x%08lx\r\n",
        (unsigned long)(slice + VRING_TX_OFFSET));
    LOG("[echo]   vring 1         0x%08lx\r\n",
        (unsigned long)(slice + VRING_RX_OFFSET));
    LOG("[echo]   buffer pool     0x%08lx + 0x%lx\r\n",
        (unsigned long)(slice + RPMSG_BUF_OFFSET),
        (unsigned long)RPMSG_BUF_SIZE);
}

/**
 * @brief  Send one frame with a bounded wait for a free transmit buffer.
 * @param  p_ept       Endpoint whose peer address is already known
 * @param  p_data      Payload to transmit
 * @param  len         Payload length [byte]; must be <= RPMSG_MAX_PAYLOAD
 * @param  timeout_ms  Upper bound on the retry loop [ms]
 * @retval 0           Frame handed to the virtqueue
 * @retval -ETIMEDOUT  No transmit buffer became free in time
 * @retval -EINVAL     Bad argument
 * @retval <0          RPMsg error code returned by rpmsg_trysend()
 * @note   Uses rpmsg_trysend() rather than rpmsg_send() because the latter
 *         spins without any upper bound when the buffer pool is exhausted.
 */
static int send_frame(st_virtio_endpoint_t *p_ept, const void *p_data,
                      uint32_t len, uint32_t timeout_ms)
{
    const TickType_t start_tick = xTaskGetTickCount();
    const TickType_t limit      = pdMS_TO_TICKS(timeout_ms);
    int              ret;

    if ((p_ept == NULL) || (p_data == NULL) || (len > RPMSG_MAX_PAYLOAD))
    {
        return -EINVAL;
    }

    while (true)
    {
        ret = rpmsg_trysend(p_ept, p_data, (int)len);
        if (ret >= 0)
        {
            ret = 0;
            break;
        }

        /* Anything other than an empty buffer pool is a hard failure. */
        if (ret != RPMSG_ERR_NO_BUFF)
        {
            break;
        }

        /* Unsigned subtraction keeps this correct across tick wrap-around. */
        if ((TickType_t)(xTaskGetTickCount() - start_tick) >= limit)
        {
            ret = -ETIMEDOUT;
            break;
        }

        /* Let the VirtIO poll task reclaim transmit buffers. */
        vTaskDelay(pdMS_TO_TICKS(SEND_RETRY_PERIOD_MS));
    }

    return ret;
}

/**
 * @brief  Print one received payload on the console.
 * @param  p_data  Payload buffer owned by the VirtIO layer
 * @param  len     Payload length [byte]
 * @param  src     Source endpoint address of the sender
 * @note   The payload is arbitrary bytes from the host: it carries no
 *         terminator and may hold control characters, so it must never be
 *         handed to "%s" directly.  Clamp, copy, replace anything unprintable
 *         and terminate.
 */
static void print_payload(const void *p_data, size_t len, uint32_t src)
{
    size_t copy_len = (len < RPMSG_MAX_PAYLOAD) ? len : RPMSG_MAX_PAYLOAD;
    size_t i;

    (void)memcpy(s_text, p_data, copy_len);

    for (i = 0U; i < copy_len; i++)
    {
        const uint8_t c = (uint8_t)s_text[i];

        if ((c < ASCII_PRINTABLE_FIRST) || (c > ASCII_PRINTABLE_LAST))
        {
            s_text[i] = '.';
        }
    }
    s_text[copy_len] = '\0';

    LOG("[echo] #%u from 0x%lx, %u byte: \"%s\"\r\n",
        (unsigned int)s_rx_frames, (unsigned long)src,
        (unsigned int)len, s_text);
}

/***********************************************************************************************************************
 * RPMsg endpoint
 **********************************************************************************************************************/

/**
 * @brief  Print one received frame and echo it back to the host.
 * @param  p_ept   Endpoint the frame arrived on
 * @param  p_data  Payload buffer owned by the VirtIO layer
 * @param  len     Payload length [byte]
 * @param  src     Source endpoint address of the sender
 * @param  p_priv  Private data registered with the endpoint (unused)
 * @retval RPMSG_SUCCESS  Always; a send failure is counted, not propagated
 * @note   Runs in the BSP Virtio_Task context at priority
 *         configMAX_PRIORITIES-1, not in an ISR, so printf() is safe here.
 *         p_data is only valid for the duration of this call: the VirtIO
 *         layer returns the buffer to the vring as soon as it returns.
 */
static int rpmsg_endpoint_cb(st_virtio_endpoint_t *p_ept, void *p_data,
                             size_t len, uint32_t src, void *p_priv)
{
    (void)p_priv;

    /* The Linux client signals teardown with a bare 32-bit magic word.
     * memcpy() avoids an unaligned 32-bit load on a payload the host may
     * have placed at any offset. */
    if (len >= sizeof(uint32_t))
    {
        uint32_t tag;

        (void)memcpy(&tag, p_data, sizeof(tag));
        if (tag == (uint32_t)RPMSG_SHUTDOWN_MSG)
        {
            LOG("[echo] shutdown message received\r\n");
            s_shutdown_req = true;
            return RPMSG_SUCCESS;
        }
    }

    s_rx_frames++;
    s_rx_bytes += (uint32_t)len;

    print_payload(p_data, len, src);

    /* True echo: hand the exact bytes back so the host sees what it sent.
     * A short timeout is used because blocking here stalls the poll task
     * that feeds every other endpoint on this VirtIO instance. */
    if (send_frame(p_ept, p_data, (uint32_t)len, SEND_TIMEOUT_MS) == 0)
    {
        s_tx_frames++;
    }
    else
    {
        s_tx_errors++;
    }

    return RPMSG_SUCCESS;
}

/**
 * @brief  Handle the peer destroying its endpoint.
 * @param  p_ept  Endpoint being unbound
 */
static void rpmsg_service_unbind(st_virtio_endpoint_t *p_ept)
{
    (void)p_ept;

    LOG("[echo] remote endpoint destroyed\r\n");
    s_shutdown_req = true;
}

/***********************************************************************************************************************
 * Tasks
 **********************************************************************************************************************/

/**
 * @brief  Show that the CR52 is alive while OpenAMP waits for the host.
 * @param  pvParameters  Unused
 * @note   R_VIRTIO_BE_Create() blocks until Linux sets DRIVER_OK.  That wait
 *         yields through metal_cpu_yield() -> vTaskDelay(1), so this
 *         lower-priority task still gets scheduled.
 */
static void heartbeat_task(void *pvParameters)
{
    uint32_t ticks_waited = 0U;

    (void)pvParameters;

    while (!s_link_up)
    {
        LOG("[echo] waiting for Linux remoteproc... %u s\r\n",
            (unsigned int)(ticks_waited * HEARTBEAT_PERIOD_MS / 1000U));
        ticks_waited++;
        vTaskDelay(pdMS_TO_TICKS(HEARTBEAT_PERIOD_MS));
    }

    vTaskDelete(NULL);
}

/**
 * @brief  Bring up the RPMsg back end and serve echo requests.
 * @param  pvParameters  Unused
 */
static void echo_task(void *pvParameters)
{
    st_virtio_instance_ctrl_t *p_virtio;
    const e_mfis_channel_t     mfis_ch = (e_mfis_channel_t)RPMSG_APP_MFIS_CH;
    uint32_t                   last_rx = 0U;

    (void)pvParameters;

    print_versions();
    print_memory_map(mfis_ch);

    /* Blocks inside rpmsg_init_vdev() until the Linux side sets DRIVER_OK.
     * The resource table, vrings and buffer pool are all derived from the
     * channel slice base by the BSP driver, so no layout data is passed in. */
    p_virtio = R_VIRTIO_BE_Create(mfis_ch);
    s_link_up = true;

    if (p_virtio == NULL)
    {
        LOG("[echo] FAIL: R_VIRTIO_BE_Create\r\n");
    }
    else if (R_VIRTIO_CreateEP(p_virtio, &s_endpoint, RPMSG_SERVICE_NAME,
                               rpmsg_endpoint_cb, rpmsg_service_unbind,
                               NULL) != 0U)
    {
        LOG("[echo] FAIL: R_VIRTIO_CreateEP\r\n");
    }
    else
    {
        LOG("[echo] endpoint \"%s\" created\r\n", RPMSG_SERVICE_NAME);
        LOG("[echo] tx buffer %u byte, rx buffer %u byte\r\n",
            (unsigned int)rpmsg_get_tx_buffer_size(&s_endpoint),
            (unsigned int)rpmsg_get_rx_buffer_size(&s_endpoint));
        LOG("[echo] ready, printing and echoing every frame from the host\r\n");

        /* The BSP driver runs platform_poll() in its own Virtio_Task and the
         * endpoint callback does the printing and the echo, so this loop only
         * has to report totals and watch for teardown. */
        while (!s_shutdown_req)
        {
            vTaskDelay(pdMS_TO_TICKS(STATS_PERIOD_MS));

            if (s_rx_frames != last_rx)
            {
                LOG("[echo] total rx %u frames / %u byte, tx %u frames, "
                    "errors %u\r\n",
                    (unsigned int)s_rx_frames, (unsigned int)s_rx_bytes,
                    (unsigned int)s_tx_frames, (unsigned int)s_tx_errors);
                last_rx = s_rx_frames;
            }
        }

        LOG("[echo] stopping: rx %u, tx %u, errors %u\r\n",
            (unsigned int)s_rx_frames, (unsigned int)s_tx_frames,
            (unsigned int)s_tx_errors);

        (void)R_VIRTIO_ReleaseEP(&s_endpoint);
        (void)R_VIRTIO_Release(p_virtio);
    }

    LOG("<APP_END>\r\n");

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/***********************************************************************************************************************
 * Entry point
 **********************************************************************************************************************/

/**
 * @brief  Application entry point.
 * @retval Never returns; 0 only to satisfy the signature.
 */
int main(void)
{
    setup_hardware();

    /* xTaskCreate takes the TCB and the stack from the newlib heap bounded by
     * _HEAP_SIZE in the linker script, so it can fail.  Report it with
     * printf_raw: the scheduler is not running yet and newlib's printf would
     * itself need the heap that just ran out. */
    if (xTaskCreate(heartbeat_task, "rpmsgHb", HEARTBEAT_TASK_STACK_WORDS,
                    NULL, HEARTBEAT_TASK_PRIORITY, NULL) != pdPASS)
    {
        LOG_RAW("[echo] FAIL: out of heap creating rpmsgHb\r\n");
    }

    if (xTaskCreate(echo_task, "rpmsgEcho", ECHO_TASK_STACK_WORDS,
                    NULL, ECHO_TASK_PRIORITY, NULL) != pdPASS)
    {
        LOG_RAW("[echo] FAIL: out of heap creating rpmsgEcho\r\n");
        return -1;
    }

    vTaskStartScheduler();

    /* Only reached if the idle task could not be created. */
    for (;;)
    {
    }

    return 0;
}

/*-----------------------------------------------------------*/

void vMainAssertCalled(const char *pcFileName, uint32_t ulLineNumber)
{
    /* Don't use printf as it uses FreeRTOS resources */
    LOG_RAW("ASSERT!  Line %d of file %s\n", ulLineNumber, pcFileName);
    taskENTER_CRITICAL();
    for (;;)
    {
    }
}

void vDeleteCallingTask(void)
{
    vTaskDelete(NULL);
}
