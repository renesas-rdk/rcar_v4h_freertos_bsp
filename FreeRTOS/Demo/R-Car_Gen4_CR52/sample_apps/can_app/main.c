/*
 * SPDX-License-Identifier: MIT
 */

/*
 * CAN / CAN-FD test app. It runs 8 tests one after the other:
 *
 *   Test 1: classic CAN,  internal loopback                 - no wiring. Frame stays inside the controller.
 *   Test 2: CAN-FD,       internal loopback                 - no wiring. Frame stays inside the controller.
 *   Test 3: CAN-FD,       external loopback                 - no wiring. Frame goes out of the TX pin and comes back to the RX pin.
 *   Test 4: classic CAN,  channel A <-> channel B           - wire CANH-CANH, CANL-CANL and GND-GND between the 2 channels.
 *   Test 5: CAN-FD,       channel A <-> channel B           - same wiring as Test 4.
 *   Test 6: classic CAN,  internal loopback, RX by DMA      - like Test 1, but the RX FIFO is read by the DMAC.
 *   Test 7: CAN-FD,       internal loopback, RX by DMA      - like Test 2, with frames up to 64 bytes (big frame).
 *   Test 8: CAN-FD,       channel A <-> channel B, RX by DMA - like Test 5, DMA receive on both channels (wired).
 *
 * "RX by DMA" = canfd_cfg_t.use_dma = true. The test code is the same as without DMA: only R_CANFD_Receive works
 * differently inside the driver (the DMAC copies the RX FIFO window to memory, the DMAC interrupt wakes the task).
 *
 * For every frame the app prints the frame it sends (TX) and the frame it gets back (RX), compares them field by
 * field and prints PASS or FAIL. The driver also prints register dumps (see CANFD_DEBUG in r_canfd.c).
 */

#include "FreeRTOS.h"
#include "task.h"
#include "interrupts.h"
#include "stdio.h"
#include <string.h>

#include "pfc/r_pfc_api.h"
#include "device_tree.h"
#include "board_cfg.h"
#include "can/r_canfd.h"

#define main_CAN_TASK_PRIORITY        ( tskIDLE_PRIORITY + 1 )
#define CAN_APP_SIZE                  (configMINIMAL_STACK_SIZE * 4)

/* Hardware CAN-FD channels used by the test. V4H_WHITEHAWK / V4H_SPARROWHAWK come from -DBSP_BOARD=... in CMake. */
#if defined(V4H_WHITEHAWK)
#define CAN_APP_CH_A                  3U
#define CAN_APP_CH_B                  2U
#elif defined(V4H_SPARROWHAWK)
#define CAN_APP_CH_A                  3U
#define CAN_APP_CH_B                  4U
#else
#error "can_app: unsupported board, build with -DBSP_BOARD=v4h_whitehawk or -DBSP_BOARD=v4h_sparrowhawk"
#endif

#define CAN_APP_NOMINAL_BITRATE       500000U
#define CAN_APP_DATA_BITRATE          2000000U
#define CAN_APP_TIMEOUT_MS            100U
#define CAN_APP_MAX_FRAMES            2U

static void prvSetupHardware( void );
static void prvCANTask( void *pvParameters );
static void prvMakeFrame( canfd_frame_t *f, uint32_t id, bool extended, bool fd, bool brs, uint8_t len, uint8_t first );
static void prvPrintFrame( const char *tag, const canfd_frame_t *f );
static bool prvCompareFrames( const char *name, const canfd_frame_t *tx, const canfd_frame_t *rx );
static bool prvTransfer( const char *name, canfd_instance_ctrl_t *tx, canfd_instance_ctrl_t *rx, const canfd_frame_t *frame );
static bool prvRunFrames( const char *name, canfd_instance_ctrl_t *tx, canfd_instance_ctrl_t *rx,
                          const canfd_frame_t *frames, uint32_t count );
static bool prvTestLoopback( const char *title, canfd_mode_t mode, uint32_t data_bitrate, bool use_dma,
                             const canfd_frame_t *frames, uint32_t count );
static bool prvTestTwoChannels( const char *title, uint32_t data_bitrate, bool use_dma,
                                const canfd_frame_t *frames, uint32_t count );

int main( void )
{
    prvSetupHardware();
    xTaskCreate( prvCANTask, "prvCANTask", CAN_APP_SIZE, NULL, main_CAN_TASK_PRIORITY, NULL );
    vTaskStartScheduler();

    for( ;; )
    {
    }

    return 0;
}

static void prvSetupHardware( void )
{
    int pfc_status;
    int8_t clk_status;

    portDISABLE_INTERRUPTS();
    Irq_Setup();

    clk_status = enable_device_modules_clock();
    if (clk_status != 0)
    {
        printf("Module clock enable failed: %d\r\n", clk_status);
    }

    pfc_status = pfcInitModules(getModuleConfigs());
    if (pfc_status != 0)
    {
        printf("PFC initialization failed: %d\r\n", pfc_status);
    }
}

/* Fill a frame; data bytes are first, first+1, first+2, ... */
static void prvMakeFrame( canfd_frame_t *f, uint32_t id, bool extended, bool fd, bool brs, uint8_t len, uint8_t first )
{
    uint32_t i;

    memset(f, 0, sizeof(*f));
    f->id       = id;
    f->extended = extended;
    f->fd       = fd;
    f->brs      = brs;
    f->len      = len;
    for (i = 0; i < len; i++)
    {
        f->data[i] = (uint8_t)(first + i);
    }
}

static void prvPrintFrame( const char *tag, const canfd_frame_t *f )
{
    uint32_t i;

    printf("    %s: id=0x%lX (%s) %s%s len=%u data:", tag, (unsigned long)f->id,
           f->extended ? "29-bit" : "11-bit", f->fd ? "CAN-FD" : "CAN", (f->fd && f->brs) ? " BRS" : "", f->len);
    for (i = 0; i < f->len; i++)
    {
        printf(" %02X", f->data[i]);
    }
    printf("\r\n");
}

/* Compare field by field and say which one is different */
static bool prvCompareFrames( const char *name, const canfd_frame_t *tx, const canfd_frame_t *rx )
{
    bool same = true;

    if (tx->id != rx->id)
    {
        printf("    [%s] DIFF id: sent 0x%lX, got 0x%lX\r\n", name, (unsigned long)tx->id, (unsigned long)rx->id);
        same = false;
    }
    if (tx->extended != rx->extended)
    {
        printf("    [%s] DIFF extended: sent %d, got %d\r\n", name, (int)tx->extended, (int)rx->extended);
        same = false;
    }
    if (tx->fd != rx->fd)
    {
        printf("    [%s] DIFF fd flag: sent %d, got %d\r\n", name, (int)tx->fd, (int)rx->fd);
        same = false;
    }
    if (tx->fd && (tx->brs != rx->brs))
    {
        printf("    [%s] DIFF brs flag: sent %d, got %d\r\n", name, (int)tx->brs, (int)rx->brs);
        same = false;
    }
    if (tx->len != rx->len)
    {
        printf("    [%s] DIFF len: sent %u, got %u\r\n", name, tx->len, rx->len);
        same = false;
    }
    else if (memcmp(tx->data, rx->data, tx->len) != 0)
    {
        uint32_t i;

        for (i = 0; i < tx->len; i++)
        {
            if (tx->data[i] != rx->data[i])
            {
                printf("    [%s] DIFF data[%lu]: sent %02X, got %02X\r\n", name, (unsigned long)i, tx->data[i], rx->data[i]);
                break;
            }
        }
        same = false;
    }

    return same;
}

static bool prvTransfer( const char *name, canfd_instance_ctrl_t *tx, canfd_instance_ctrl_t *rx, const canfd_frame_t *frame )
{
    canfd_frame_t rx_frame;
    int ret;
    bool same;

    printf("  --- %s ---\r\n", name);
    prvPrintFrame("TX", frame);

    ret = R_CANFD_Send(tx, frame, CAN_APP_TIMEOUT_MS);
    if (ret != 0)
    {
        printf("  [%s] send failed: %d  => FAIL\r\n", name, ret);
        R_CANFD_DebugDump(tx, "after send failure");
        return false;
    }

    ret = R_CANFD_Receive(rx, &rx_frame, CAN_APP_TIMEOUT_MS);
    if (ret != 0)
    {
        printf("  [%s] receive failed: %d  => FAIL\r\n", name, ret);
        R_CANFD_DebugDump(rx, "after receive failure");
        return false;
    }

    prvPrintFrame("RX", &rx_frame);

    same = prvCompareFrames(name, frame, &rx_frame);
    printf("  [%s] %s\r\n", name, same ? "PASS (RX is the same as TX)" : "FAIL (RX is different from TX)");
    return same;
}

/* Send every frame in the list from tx to rx and compare. Runs all frames even if one fails. */
static bool prvRunFrames( const char *name, canfd_instance_ctrl_t *tx, canfd_instance_ctrl_t *rx,
                          const canfd_frame_t *frames, uint32_t count )
{
    bool pass = true;
    uint32_t i;

    for (i = 0; i < count; i++)
    {
        if (!prvTransfer(name, tx, rx, &frames[i]))
        {
            pass = false;
        }
    }
    return pass;
}

/* Loopback on channel A. data_bitrate = 0 opens the channel as classic CAN only, otherwise as CAN-FD. */
static bool prvTestLoopback( const char *title, canfd_mode_t mode, uint32_t data_bitrate, bool use_dma,
                             const canfd_frame_t *frames, uint32_t count )
{
    canfd_instance_ctrl_t *can_a = NULL;
    const canfd_cfg_t cfg =
    {
        .nominal_bitrate = CAN_APP_NOMINAL_BITRATE,
        .data_bitrate    = data_bitrate,
        .mode            = mode,
        .use_dma         = use_dma,      /* true = R_CANFD_Receive copies the RX FIFO with the DMAC */
    };
    int ret;
    bool pass;

    printf("%s\r\n", title);

    ret = R_CANFD_Open(CAN_APP_CH_A, &cfg, &can_a);
    if (ret != 0)
    {
        printf("  channel %u open failed: %d\r\n", (unsigned)CAN_APP_CH_A, ret);
        return false;
    }

    pass = prvRunFrames("A->A", can_a, can_a, frames, count);

    (void)R_CANFD_Close(can_a);
    return pass;
}

/* Channel A <-> channel B on a wired bus, both directions. data_bitrate = 0 means classic CAN only on both channels. */
static bool prvTestTwoChannels( const char *title, uint32_t data_bitrate, bool use_dma,
                                const canfd_frame_t *frames, uint32_t count )
{
    canfd_instance_ctrl_t *can_a = NULL;
    canfd_instance_ctrl_t *can_b = NULL;
    const canfd_cfg_t cfg =
    {
        .nominal_bitrate = CAN_APP_NOMINAL_BITRATE,
        .data_bitrate    = data_bitrate,
        .mode            = CANFD_MODE_NORMAL,
        .use_dma         = use_dma,      /* true = R_CANFD_Receive copies the RX FIFO with the DMAC */
    };
    int ret;
    bool pass;

    printf("%s\r\n", title);

    ret = R_CANFD_Open(CAN_APP_CH_A, &cfg, &can_a);
    if (ret != 0)
    {
        printf("  channel %u open failed: %d\r\n", (unsigned)CAN_APP_CH_A, ret);
        return false;
    }

    ret = R_CANFD_Open(CAN_APP_CH_B, &cfg, &can_b);
    if (ret != 0)
    {
        printf("  channel %u open failed: %d\r\n", (unsigned)CAN_APP_CH_B, ret);
        (void)R_CANFD_Close(can_a);
        return false;
    }

    pass  = prvRunFrames("A->B", can_a, can_b, frames, count);
    pass &= prvRunFrames("B->A", can_b, can_a, frames, count);

    (void)R_CANFD_Close(can_b);
    (void)R_CANFD_Close(can_a);
    return pass;
}

static void prvCANTask( void *pvParameters )
{
    canfd_frame_t classic_frames[CAN_APP_MAX_FRAMES];
    canfd_frame_t fd_frames[CAN_APP_MAX_FRAMES];
    bool pass1, pass2, pass3, pass4, pass5, pass6, pass7, pass8;

    (void)pvParameters;

    printf("CAN app start (A = hardware channel %u, B = hardware channel %u)\r\n",
           (unsigned)CAN_APP_CH_A, (unsigned)CAN_APP_CH_B);

    /* Classic CAN frames: 11-bit 8 bytes, 29-bit 4 bytes */
    prvMakeFrame(&classic_frames[0], 0x123U,      false, false, false, 8U,  0x11U);
    prvMakeFrame(&classic_frames[1], 0x18DAF110U, true,  false, false, 4U,  0x55U);

    /* CAN-FD frames: 29-bit 16 bytes with BRS, 11-bit 64 bytes (the biggest CAN-FD frame) without BRS */
    prvMakeFrame(&fd_frames[0], 0x18DB33F1U, true,  true, true,  16U, 0xA0U);
    prvMakeFrame(&fd_frames[1], 0x456U,      false, true, false, 64U, 0x00U);

    /* Tests 1-5: the RX FIFO is read by the CPU */
    pass1 = prvTestLoopback("Test 1: classic CAN, internal loopback",
                            CANFD_MODE_INTERNAL_LOOPBACK, 0U, false, classic_frames, CAN_APP_MAX_FRAMES);
    pass2 = prvTestLoopback("Test 2: CAN-FD, internal loopback",
                            CANFD_MODE_INTERNAL_LOOPBACK, CAN_APP_DATA_BITRATE, false, fd_frames, CAN_APP_MAX_FRAMES);
    pass3 = prvTestLoopback("Test 3: CAN-FD, external loopback",
                            CANFD_MODE_EXTERNAL_LOOPBACK, CAN_APP_DATA_BITRATE, false, fd_frames, CAN_APP_MAX_FRAMES);
    pass4 = prvTestTwoChannels("Test 4: classic CAN, channel A <-> channel B (needs CANH/CANL/GND wired)",
                               0U, false, classic_frames, CAN_APP_MAX_FRAMES);
    pass5 = prvTestTwoChannels("Test 5: CAN-FD, channel A <-> channel B (needs CANH/CANL/GND wired)",
                               CAN_APP_DATA_BITRATE, false, fd_frames, CAN_APP_MAX_FRAMES);

    /* Tests 6-8: same frames, but the RX FIFO is read by the DMAC (canfd_cfg_t.use_dma = true) */
    pass6 = prvTestLoopback("Test 6: classic CAN, internal loopback, RX by DMA",
                            CANFD_MODE_INTERNAL_LOOPBACK, 0U, true, classic_frames, CAN_APP_MAX_FRAMES);
    pass7 = prvTestLoopback("Test 7: CAN-FD, internal loopback, RX by DMA (frames up to 64 bytes)",
                            CANFD_MODE_INTERNAL_LOOPBACK, CAN_APP_DATA_BITRATE, true, fd_frames, CAN_APP_MAX_FRAMES);
    pass8 = prvTestTwoChannels("Test 8: CAN-FD, channel A <-> channel B, RX by DMA (needs CANH/CANL/GND wired)",
                               CAN_APP_DATA_BITRATE, true, fd_frames, CAN_APP_MAX_FRAMES);

    printf("Result:\r\n");
    printf("  Test 1 classic CAN, internal loopback             : %s\r\n", pass1 ? "PASS" : "FAIL");
    printf("  Test 2 CAN-FD, internal loopback                  : %s\r\n", pass2 ? "PASS" : "FAIL");
    printf("  Test 3 CAN-FD, external loopback                  : %s\r\n", pass3 ? "PASS" : "FAIL");
    printf("  Test 4 classic CAN, channel A <-> B (wired)       : %s\r\n", pass4 ? "PASS" : "FAIL");
    printf("  Test 5 CAN-FD, channel A <-> B (wired)            : %s\r\n", pass5 ? "PASS" : "FAIL");
    printf("  Test 6 classic CAN, internal loopback, RX by DMA  : %s\r\n", pass6 ? "PASS" : "FAIL");
    printf("  Test 7 CAN-FD, internal loopback, RX by DMA       : %s\r\n", pass7 ? "PASS" : "FAIL");
    printf("  Test 8 CAN-FD, channel A <-> B (wired), RX by DMA : %s\r\n", pass8 ? "PASS" : "FAIL");

    for (;;) {
        vTaskDelay(1000);
    }
}
