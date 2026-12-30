/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file  main.c
 * @brief Linux userspace RPMsg client for the R-Car V4H CR52 echo sample.
 *
 * Peer of FreeRTOS/Demo/R-Car_Gen4_CR52/sample_apps/virtio_rpmsg/virtio_rpmsg_echo.c.
 * The CR52 prints every frame it receives and returns it byte for byte, so a
 * healthy run reports "sent n, received n" with matching payloads.
 *
 * Unlike the rpmsg_char based client this replaces, nothing here needs a
 * kernel remoteproc or rpmsg driver: the process is the virtio driver.  That
 * is what makes polling mode possible on a V4H without MFIS interrupts.
 *
 * Start-up order:
 *   1. CR52 boots, R_VIRTIO_BE_Create() publishes the resource table and then
 *      blocks in rpmsg_virtio_wait_remote_ready().
 *   2. This program attaches, takes the virtio driver role and sets DRIVER_OK,
 *      which releases the CR52.
 *   3. The CR52 creates its endpoint and announces "rpmsg-client-sample".
 *   4. The announcement fills in the destination address of the endpoint
 *      registered below, is_rpmsg_ept_ready() turns true, traffic can flow.
 *
 * Both sides announce.  rpmsg_create_ept() sends RPMSG_NS_CREATE whenever the
 * name is set, the device supports name service and dest is RPMSG_ADDR_ANY,
 * which is the case here, so the CR52 learns this endpoint's address from the
 * announcement rather than from the first inbound frame.  The note in the CR52
 * Readme about "no name-service announcement back" describes the *kernel*
 * rpmsg bus, not this client.
 */

#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <openamp/open_amp.h>

#include "openamp_rpmsg_cfg.h"
#include "platform_info.h"
#include "rsc_table.h"

/** Marker an automated harness can look for, same as the CR52 samples use. */
#define APP_END_MARKER "<APP_END>"

/** Set from SIGINT / SIGTERM. */
static volatile sig_atomic_t s_force_stop = 0;

/** The one endpoint this sample owns. */
static struct rpmsg_endpoint s_ept;

/** Counters for the run summary. */
static unsigned int s_tx_frames = 0U;
static unsigned int s_rx_frames = 0U;
static unsigned int s_rx_bytes  = 0U;
static unsigned int s_err_count = 0U;

/** Resolved options. */
typedef struct {
    st_v4h_platform_cfg_t platform;
    const char           *svc_name;
    uint32_t              local_addr;
    int                   send_count;
    const char           *message;
    long                  ept_timeout_ms;
    long                  reply_timeout_ms;
    long                  send_interval_ms;
} st_app_cfg_t;

/**
 * @brief  Monotonic milliseconds, for timeouts that survive a clock step.
 * @retval Elapsed time since an arbitrary epoch [ms]
 */
static long now_ms(void)
{
    struct timespec ts;

    (void)clock_gettime(CLOCK_MONOTONIC, &ts);

    return (ts.tv_sec * 1000L) + (ts.tv_nsec / 1000000L);
}

/**
 * @brief Record SIGINT / SIGTERM; the poll loops check the flag.
 * @param signum Signal number, unused
 */
static void stop_handler(int signum)
{
    (void)signum;
    s_force_stop = 1;
}

/**
 * @brief  Print a payload, replacing anything unprintable.
 * @param  p_data Payload
 * @param  len    Payload length [byte]
 * @note   The bytes come from the remote: no terminator, possibly control
 *         characters, so they are clamped and sanitised before "%s".
 */
static void print_payload(const void *p_data, size_t len)
{
    const uint8_t *p_src = p_data;
    char           text[CFG_RPMSG_MAX_PAYLOAD + 1];
    size_t         i;

    for (i = 0U; (i < len) && (i < (size_t)CFG_RPMSG_MAX_PAYLOAD); i++) {
        text[i] = ((p_src[i] >= 0x20U) && (p_src[i] <= 0x7EU)) ? (char)p_src[i] : '.';
    }
    text[i] = '\0';

    printf("  reply %zu byte: \"%s\"\n", len, text);
}

/**
 * @brief  Endpoint receive callback.
 * @param  p_ept  Endpoint the frame arrived on
 * @param  p_data Payload
 * @param  len    Payload length [byte]
 * @param  src    Source address of the remote endpoint
 * @param  p_priv User data, unused
 * @retval RPMSG_SUCCESS
 * @note   Runs from inside platform_poll(); it must not block.
 */
static int ept_rx_cb(struct rpmsg_endpoint *p_ept, void *p_data, size_t len,
                     uint32_t src, void *p_priv)
{
    (void)p_ept;
    (void)p_priv;

    s_rx_frames++;
    s_rx_bytes += (unsigned int)len;

    LPDEBUG("frame from 0x%x", src);
    print_payload(p_data, len);

    return RPMSG_SUCCESS;
}

/**
 * @brief Called when the remote destroys the service.
 * @param p_ept Endpoint being unbound
 */
static void ept_unbind_cb(struct rpmsg_endpoint *p_ept)
{
    LPRINTF("remote endpoint destroyed");
    rpmsg_destroy_ept(p_ept);
}

/**
 * @brief Name-service announcement for a service with no endpoint waiting.
 * @param rdev  RPMsg device
 * @param name  Announced service name
 * @param dest  Remote endpoint address
 * @note  The endpoint is registered before the announcement arrives, so
 *        rpmsg_virtio_ns_callback() binds it directly and this is only
 *        reached when the names do not match.  Saying so is the point.
 */
static void rpmsg_ns_bind(struct rpmsg_device *rdev, const char *name, uint32_t dest)
{
    (void)rdev;

    LPERROR("unexpected service \"%s\" at 0x%x announced by the CR52", name, dest);
    LPERROR("  this side is waiting for \"%s\"; the names must match exactly",
            s_ept.name);
}

/**
 * @brief  Poll until the predicate holds, a timeout expires or a signal lands.
 * @param  rproc       remoteproc instance
 * @param  timeout_ms  Maximum wait [ms]
 * @param  p_ready     Predicate evaluated between poll iterations
 * @retval 0        The predicate became true
 * @retval -ETIMEDOUT Timed out
 * @retval -EINTR   SIGINT / SIGTERM arrived
 */
static int poll_until(struct remoteproc *rproc, long timeout_ms,
                      int (*p_ready)(void))
{
    long deadline = now_ms() + timeout_ms;

    while (p_ready() == 0) {
        if (s_force_stop != 0) {
            return -EINTR;
        }
        if (now_ms() > deadline) {
            return -ETIMEDOUT;
        }
        (void)platform_poll(rproc);
    }

    return 0;
}

/**
 * @brief  Keep polling for a fixed time, a signal ends the wait early.
 * @param  rproc       remoteproc instance
 * @param  duration_ms Time to spend polling [ms]
 * @retval 0        The full duration elapsed
 * @retval -EINTR   SIGINT / SIGTERM arrived
 * @note   Polls instead of sleeping so a late or unsolicited frame from the
 *         CR52 is still consumed and its kick flag cleared during the gap.
 */
static int poll_for(struct remoteproc *rproc, long duration_ms)
{
    long deadline = now_ms() + duration_ms;

    while (now_ms() < deadline) {
        if (s_force_stop != 0) {
            return -EINTR;
        }
        (void)platform_poll(rproc);
    }

    return 0;
}

/** @brief Predicate: the endpoint has learned the remote address. */
static int ept_is_ready(void)
{
    return (int)is_rpmsg_ept_ready(&s_ept);
}

/** Replies expected so far; read by reply_arrived(). */
static unsigned int s_expect_rx = 0U;

/** @brief Predicate: the expected number of replies has arrived. */
static int reply_arrived(void)
{
    return (s_rx_frames >= s_expect_rx) ? 1 : 0;
}

/**
 * @brief  Send the configured messages and collect the echoes.
 * @param  rproc  remoteproc instance
 * @param  p_cfg  Resolved options
 * @retval 0 on success, negative errno otherwise
 */
static int run_echo_test(struct remoteproc *rproc, const st_app_cfg_t *p_cfg)
{
    char msg[CFG_RPMSG_MAX_PAYLOAD];
    int  ret;
    int  i;

    LPRINTF("sending %d message(s) to \"%s\"", p_cfg->send_count, p_cfg->svc_name);

    for (i = 0; i < p_cfg->send_count; i++) {
        int len = snprintf(msg, sizeof(msg), "%s #%d", p_cfg->message, i);

        if (len < 0) {
            return -EINVAL;
        }
        if (len > CFG_RPMSG_MAX_PAYLOAD) {
            len = CFG_RPMSG_MAX_PAYLOAD;
        }

        ret = rpmsg_send(&s_ept, msg, len);
        if (ret < 0) {
            LPERROR("rpmsg_send #%d failed: %d", i, ret);
            s_err_count++;
            return ret;
        }
        s_tx_frames++;

        /*
         * Wait for this echo before sending the next one.  The CR52 replies
         * from inside its receive callback, so the round trip is bounded by
         * two poll periods plus the 1 ms tick of its Virtio_Task.
         */
        s_expect_rx = (unsigned int)i + 1U;
        ret = poll_until(rproc, p_cfg->reply_timeout_ms, reply_arrived);
        if (ret == -EINTR) {
            LPRINTF("interrupted");
            return ret;
        }
        if (ret == -ETIMEDOUT) {
            LPERROR("no reply to message #%d within %ld ms", i, p_cfg->reply_timeout_ms);
            LPERROR("  check the kick flags; see the troubleshooting table in README.md");
            s_err_count++;
            return ret;
        }

        /* Pace the next send; nothing to wait for after the last one. */
        if ((p_cfg->send_interval_ms > 0L) && ((i + 1) < p_cfg->send_count)) {
            ret = poll_for(rproc, p_cfg->send_interval_ms);
            if (ret == -EINTR) {
                LPRINTF("interrupted");
                return ret;
            }
        }
    }

    return 0;
}

static void usage(const char *argv0)
{
    printf("usage: %s [options]\n", argv0);
    printf("  -c <n>     channel index 0..%u            (default 0)\n", CFG_CH_MAX - 1U);
    printf("  -u <name>  UIO platform device name      (default %s)\n", CFG_UIO_DEV_NAME0);
    printf("  -M         map through %s instead of UIO\n", CFG_DEVMEM_PATH);
    printf("  -n <name>  service name                  (default %s)\n", CFG_RPMSG_SVC_NAME);
    printf("  -a <addr>  local endpoint address        (default 0x%x)\n", CFG_LOCAL_EPT_ADDR);
    printf("  -s <n>     messages to send              (default 10)\n");
    printf("  -m <text>  message text                  (default \"hello from linux\")\n");
    printf("  -p <us>    poll period                   (default %ld)\n", CFG_POLL_PERIOD_US);
    printf("  -w <ms>    wait for the CR52 endpoint    (default %ld)\n", CFG_EPT_READY_TIMEOUT_MS);
    printf("  -r <ms>    wait for each reply           (default %ld)\n", CFG_REPLY_TIMEOUT_MS);
    printf("  -i <ms>    gap between sends, 0 = none   (default %ld)\n", CFG_SEND_INTERVAL_MS);
    printf("  -v         verbose\n");
    printf("  -h         this help\n");
}

/**
 * @brief  Parse the command line.
 * @param  argc   Argument count
 * @param  argv   Argument vector
 * @param  p_cfg  [out] Resolved options
 * @retval 0 to continue, 1 to exit successfully, -1 on a bad argument
 */
static int parse_args(int argc, char **argv, st_app_cfg_t *p_cfg)
{
    int uio_given = 0;
    int opt;

    p_cfg->platform.channel  = 0U;
    p_cfg->platform.backend  = V4H_BACKEND_UIO;
    p_cfg->platform.uio_name = CFG_UIO_DEV_NAME0;
    p_cfg->platform.poll_us  = CFG_POLL_PERIOD_US;
    p_cfg->svc_name          = CFG_RPMSG_SVC_NAME;
    p_cfg->local_addr        = CFG_LOCAL_EPT_ADDR;
    p_cfg->send_count        = 10;
    p_cfg->message           = "hello from linux";
    p_cfg->ept_timeout_ms    = CFG_EPT_READY_TIMEOUT_MS;
    p_cfg->reply_timeout_ms  = CFG_REPLY_TIMEOUT_MS;
    p_cfg->send_interval_ms  = CFG_SEND_INTERVAL_MS;

    while ((opt = getopt(argc, argv, "c:u:Mn:a:s:m:p:w:r:i:vh")) != -1) {
        switch (opt) {
        case 'c':
            p_cfg->platform.channel = (unsigned int)strtoul(optarg, NULL, 0);
            break;
        case 'u':
            p_cfg->platform.uio_name = optarg;
            uio_given = 1;
            break;
        case 'M':
            p_cfg->platform.backend = V4H_BACKEND_DEVMEM;
            break;
        case 'n':
            p_cfg->svc_name = optarg;
            break;
        case 'a':
            p_cfg->local_addr = (uint32_t)strtoul(optarg, NULL, 0);
            break;
        case 's':
            p_cfg->send_count = atoi(optarg);
            break;
        case 'm':
            p_cfg->message = optarg;
            break;
        case 'p':
            p_cfg->platform.poll_us = strtol(optarg, NULL, 0);
            break;
        case 'w':
            p_cfg->ept_timeout_ms = strtol(optarg, NULL, 0);
            break;
        case 'r':
            p_cfg->reply_timeout_ms = strtol(optarg, NULL, 0);
            break;
        case 'i':
            p_cfg->send_interval_ms = strtol(optarg, NULL, 0);
            break;
        case 'v':
            g_verbose = 1;
            break;
        case 'h':
            usage(argv[0]);
            return 1;
        default:
            usage(argv[0]);
            return -1;
        }
    }

    if (p_cfg->send_count <= 0) {
        LPERROR("-s needs a positive count");
        return -1;
    }

    if (p_cfg->send_interval_ms < 0L) {
        LPERROR("-i needs a non-negative interval");
        return -1;
    }

    if (p_cfg->platform.channel >= CFG_CH_MAX) {
        LPERROR("-c must be 0..%u", CFG_CH_MAX - 1U);
        return -1;
    }

    /*
     * The default UIO name only describes channel 0.  Deriving a name for
     * another channel would be guesswork, so demand an explicit one.
     */
    if ((p_cfg->platform.backend == V4H_BACKEND_UIO) &&
        (p_cfg->platform.channel != 0U) && (uio_given == 0)) {
        LPERROR("channel %u needs its UIO device name, pass -u <name>",
                p_cfg->platform.channel);
        LPERROR("  for example -u %lx.rpmsg-shm",
                CFG_CH_SLICE_PA(p_cfg->platform.channel));
        return -1;
    }

    if (strlen(p_cfg->svc_name) >= RPMSG_NAME_SIZE) {
        LPERROR("service name must be shorter than %d characters", RPMSG_NAME_SIZE);
        return -1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    st_app_cfg_t         cfg;
    struct remoteproc   *p_rproc = NULL;
    struct rpmsg_device *p_rpdev = NULL;
    int                  status  = EXIT_FAILURE;
    int                  ret;

    ret = parse_args(argc, argv, &cfg);
    if (ret != 0) {
        return (ret > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    (void)signal(SIGINT, stop_handler);
    (void)signal(SIGTERM, stop_handler);

    ret = init_system();
    if (ret != 0) {
        LPERROR("metal_init failed: %d", ret);
        return EXIT_FAILURE;
    }

    ret = platform_init(&cfg.platform, &p_rproc);
    if (ret != 0) {
        goto out_metal;
    }

    platform_dump_contract(p_rproc);

    p_rpdev = platform_create_rpmsg_vdev(p_rproc, 0U, NULL, rpmsg_ns_bind);
    if (p_rpdev == NULL) {
        goto out_platform;
    }

    LPRINTF("virtio driver ready, payload limit %d byte",
            rpmsg_virtio_get_buffer_size(p_rpdev));

    /*
     * Register before the announcement arrives: rpmsg_virtio_ns_callback()
     * then fills in dest_addr by itself and rpmsg_ns_bind() stays silent.
     */
    ret = rpmsg_create_ept(&s_ept, p_rpdev, cfg.svc_name,
                           cfg.local_addr, RPMSG_ADDR_ANY,
                           ept_rx_cb, ept_unbind_cb);
    if (ret != 0) {
        LPERROR("rpmsg_create_ept failed: %d", ret);
        goto out_vdev;
    }

    LPRINTF("waiting for the CR52 to announce \"%s\"...", cfg.svc_name);
    ret = poll_until(p_rproc, cfg.ept_timeout_ms, ept_is_ready);
    if (ret == -EINTR) {
        LPRINTF("interrupted before the endpoint was ready");
        goto out_ept;
    }
    if (ret != 0) {
        LPERROR("no name-service announcement within %ld ms", cfg.ept_timeout_ms);
        LPERROR("  the CR52 only announces after R_VIRTIO_CreateEP(); check its console");
        goto out_ept;
    }

    LPRINTF("endpoint bound: local 0x%x, remote 0x%x", s_ept.addr, s_ept.dest_addr);
    usleep(100000);

    ret = run_echo_test(p_rproc, &cfg);

    LPRINTF("sent %u, received %u frames / %u byte, errors %u",
            s_tx_frames, s_rx_frames, s_rx_bytes, s_err_count);

    if ((ret == 0) && (s_err_count == 0U) && (s_rx_frames == s_tx_frames)) {
        status = EXIT_SUCCESS;
    }

out_ept:
    rpmsg_destroy_ept(&s_ept);
out_vdev:
    platform_release_rpmsg_vdev(p_rproc, p_rpdev);
out_platform:
    platform_cleanup(p_rproc);
out_metal:
    cleanup_system();

    LPRINTF("%s", APP_END_MARKER);

    return status;
}
