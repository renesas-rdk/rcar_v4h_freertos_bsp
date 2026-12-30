/*
 * FreeRTOS Kernel V11.1.0
 * Copyright (C) 2021 Amazon.com, Inc. or its affiliates.  All Rights Reserved.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * http://www.FreeRTOS.org
 * http://github.com/FreeRTOS
 *
 */

/*
 * I2C1 (master) <-> I2C2 (slave/target) loopback test.
 *
 * Hardware setup expected by this test: I2C channel 1 and I2C channel 2 are
 * wired together on the board (SDA-SDA, SCL-SCL, shared pull-ups). Channel 1
 * acts as the bus master and channel 2 acts as a slave/target device,
 * answering at I2C_LOOPBACK_SLAVE_ADDR.
 *
 * This uses the slave-mode support added directly to drivers/i2c/r_i2c.c
 * (same driver/API as the other channels in this app). A channel
 * is put into slave mode via the normal R_I2C_Open()/i2c_master_cfg_t path by
 * setting .slave_mode = true and .slave = our own address; RX/TX buffers for
 * slave mode are supplied separately via R_I2C_SlaveBufferSet(). Slave events
 * (I2C_SLAVE_EVENT_WRITE_RECEIVED / READ_REQUESTED / STOP) are delivered
 * through the existing p_callback mechanism from ISR context, exactly like
 * the DMA channel signals completion - a
 * binary semaphore is given from the callback and the task waits on it.
 *
 * Phase 1 (master-write / slave-receive):
 *   - Master (ch1) issues R_I2C_Write() of N known bytes to the slave address.
 *   - Slave (ch2) receives them via its ISR into the RX buffer given to
 *     R_I2C_SlaveBufferSet(); I2C_SLAVE_EVENT_STOP signals the transaction
 *     with us as slave is complete.
 *   - Test compares the slave's RX buffer against the bytes the master sent.
 *
 * Phase 2 (slave-transmit / master-read), only if phase 1 passes:
 *   - Slave's TX buffer was already loaded via R_I2C_SlaveBufferSet() before
 *     phase 1 (this driver has no separate "reload tx now" call, so both
 *     buffers are set up once, up front).
 *   - Master (ch1) issues R_I2C_Read() of N bytes from the slave address.
 *   - Test compares what the master received against the slave's known TX
 *     buffer contents.
 */

/* Scheduler include files. */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "interrupts.h"
#include "stdio.h"
#include <string.h>
#include "i2c/r_i2c.h"
#define main_I2C_LOOPBACK_TASK_PRIORITY   ( tskIDLE_PRIORITY + 1 )
#include "pfc/r_pfc_api.h"

#include "device_tree.h"

#define I2C_LOOPBACK_APP_SIZE          (configMINIMAL_STACK_SIZE * 2)
#define I2C_LOOPBACK_MASTER_CHANNEL    1
#define I2C_LOOPBACK_SLAVE_CHANNEL     2
#define I2C_LOOPBACK_SLAVE_ADDR        0x5A
#define I2C_LOOPBACK_TEST_LEN          4
#define I2C_LOOPBACK_STOP_WAIT_MS      1000
#define I2C_DMA_TEST_LEN               256     /* bytes per DMA transfer */
#define I2C_DMA_PRINT_LEN              I2C_DMA_TEST_LEN   /* bytes of each buffer printed */

/*-----------------------------------------------------------*/

static void prvSetupHardware( void );
static void prvI2CLoopbackTask( void *pvParameters );
static void i2cSlaveLoopbackCallback(i2c_master_callback_args_t *p_args);
static bool prvI2CDmaRun(i2c_instance_ctrl_t *p_master, i2c_instance_ctrl_t *p_slave, bool use_irq);

static volatile i2c_master_event_t last_slave_event = (i2c_master_event_t)0;
static SemaphoreHandle_t xSlaveStopSemaphore;

/*-----------------------------------------------------------*/

int main( void )
{
    /* Configure the hardware ready to run the demo. */
    prvSetupHardware();

    xTaskCreate( prvI2CLoopbackTask, "prvI2CLoopbackTask", I2C_LOOPBACK_APP_SIZE, NULL, main_I2C_LOOPBACK_TASK_PRIORITY, NULL);

    /* Start the tasks and timer running. */
    vTaskStartScheduler();
    for( ;; )
    {
    }
    /* Don't expect to reach here. */
    return 0;
}
/*-----------------------------------------------------------*/

static void prvSetupHardware( void )
{
    /* Ensure no interrupts execute while the scheduler is in an inconsistent
    state.  Interrupts are automatically enabled when the scheduler is
    started. */
    portDISABLE_INTERRUPTS();

    Irq_Setup();
    (void)pfcInitModules(getModuleConfigs());
}

static void prvI2CLoopbackTask( void *pvParameters )
{
    vTaskDelay(6000);

    ( void ) pvParameters;

    int ret;
    bool overall_pass = true;
    bool phase1_pass = false;
    bool master_write_ok = false;

    /* Phase 1: master write -> slave receive */
    static uint8_t master_write_bytes[I2C_LOOPBACK_TEST_LEN] = { 0x11, 0x22, 0x33, 0x44 };

    /* Phase 2: slave transmit -> master read. Loaded up front via
     * R_I2C_SlaveBufferSet() before phase 1 even starts, since this driver
     * does not expose a separate "load tx now" call. */
    static uint8_t slave_tx_bytes[I2C_LOOPBACK_TEST_LEN] = { 0xAA, 0xBB, 0xCC, 0xDD };
    static uint8_t slave_rx_buf[I2C_LOOPBACK_TEST_LEN];
    static uint8_t master_read_buf[I2C_LOOPBACK_TEST_LEN];

    printf("===================================================\r\n");
    printf("I2C LOOPBACK TEST: I2C%d (master) <-> I2C%d (slave)\r\n", I2C_LOOPBACK_MASTER_CHANNEL, I2C_LOOPBACK_SLAVE_CHANNEL);
    printf("Shared slave address: 0x%02X\r\n", I2C_LOOPBACK_SLAVE_ADDR);
    printf("===================================================\r\n");

    xSlaveStopSemaphore = xSemaphoreCreateBinary();
    if (xSlaveStopSemaphore == NULL)
    {
        printf("ERROR: Cannot create semaphore for I2C slave loopback\r\n");
        for ( ;; ) { vTaskDelay(1000); }
    }

    /* ---- Open slave (I2C2) first so it is listening before the master
     * issues any transaction. ---- */
    printf("[SLAVE] Opening I2C%d as slave at address 0x%02X ...\r\n", I2C_LOOPBACK_SLAVE_CHANNEL, I2C_LOOPBACK_SLAVE_ADDR);

    i2c_instance_ctrl_t g_i2c_slave_ctrl;
    i2c_master_cfg_t g_i2c_slave_cfg =
    {
        .channel     = I2C_LOOPBACK_SLAVE_CHANNEL,
        .rate        = I2C_MASTER_RATE_FAST,
        .slave       = I2C_LOOPBACK_SLAVE_ADDR,   /* our own address in slave mode */
        .addr_mode   = I2C_MASTER_ADDR_MODE_7BIT,
        .slave_mode  = true,
        .p_callback  = i2cSlaveLoopbackCallback,
        .p_context   = &g_i2c_slave_ctrl,
    };

    ret = R_I2C_Open(&g_i2c_slave_ctrl, &g_i2c_slave_cfg);
    if (ret != 0)
    {
        printf("[SLAVE] ERROR: R_I2C_Open (slave mode) failed (ret=%d)\r\n", ret);
        for ( ;; ) { vTaskDelay(1000); }
    }
    printf("[SLAVE] I2C%d slave open OK, ICSAR programmed, SIE/SDBS enabled, waiting for address match (SAR).\r\n", I2C_LOOPBACK_SLAVE_CHANNEL);

    ret = R_I2C_SlaveBufferSet(&g_i2c_slave_ctrl,
                                slave_rx_buf, sizeof(slave_rx_buf),
                                slave_tx_bytes, sizeof(slave_tx_bytes));
    if (ret != 0)
    {
        printf("[SLAVE] ERROR: R_I2C_SlaveBufferSet failed (ret=%d)\r\n", ret);
        overall_pass = false;
    }
    else
    {
        printf("[SLAVE] RX buffer (capacity=%d) and TX buffer (%d bytes pre-loaded) registered.\r\n",
               I2C_LOOPBACK_TEST_LEN, I2C_LOOPBACK_TEST_LEN);
    }

    /* ---- Open master (I2C1). ---- */
    printf("[MASTER] Opening I2C%d as master, target address 0x%02X ...\r\n", I2C_LOOPBACK_MASTER_CHANNEL, I2C_LOOPBACK_SLAVE_ADDR);

    i2c_instance_ctrl_t g_i2c_master_ctrl;
    i2c_master_cfg_t g_i2c_master_cfg =
    {
        .channel     = I2C_LOOPBACK_MASTER_CHANNEL,
        .rate        = I2C_MASTER_RATE_FAST,
        .slave       = I2C_LOOPBACK_SLAVE_ADDR,
        .addr_mode   = I2C_MASTER_ADDR_MODE_7BIT,
        .p_callback  = NULL,
        .p_context   = &g_i2c_master_ctrl,
        .dmac_instance = DMAC_SYS1,   /* used when dma_enable is set */
        .dmac_channel  = DMAC_CHANNEL_1,
    };

    ret = R_I2C_Open(&g_i2c_master_ctrl, &g_i2c_master_cfg);
    if (ret != 0)
    {
        printf("[MASTER] ERROR: R_I2C_Open failed (ret=%d)\r\n", ret);
        R_I2C_Close(&g_i2c_slave_ctrl);
        for ( ;; ) { vTaskDelay(1000); }
    }
    printf("[MASTER] I2C%d master open OK.\r\n", I2C_LOOPBACK_MASTER_CHANNEL);

    /* ===================== PHASE 1: master write / slave receive ===================== */
    printf("---------------------------------------------------\r\n");
    printf("PHASE 1: MASTER WRITE -> SLAVE RECEIVE\r\n");
    printf("---------------------------------------------------\r\n");

    for (uint32_t i = 0; i < I2C_LOOPBACK_TEST_LEN; i++)
    {
        printf("[MASTER] TX byte[%u] = 0x%02X\r\n", i, master_write_bytes[i]);
    }

    last_slave_event = (i2c_master_event_t)0;

    printf("[MASTER] Issuing R_I2C_Write() of %d bytes to address 0x%02X ...\r\n", I2C_LOOPBACK_TEST_LEN, I2C_LOOPBACK_SLAVE_ADDR);
    ret = R_I2C_Write(&g_i2c_master_ctrl, master_write_bytes, sizeof(master_write_bytes), false);
    if (ret != 0)
    {
        printf("[MASTER] ERROR: R_I2C_Write failed (ret=%d)\r\n", ret);
        R_I2C_DebugDump(&g_i2c_master_ctrl, "master after failed write");
        R_I2C_DebugDump(&g_i2c_slave_ctrl, "slave after failed write");
        overall_pass = false;
    }
    else
    {
        master_write_ok = true;
        printf("[MASTER] Write complete, STOP condition issued.\r\n");
    }

    /* Wait for the slave ISR to signal STOP (I2C_SLAVE_EVENT_STOP). */
    printf("[SLAVE] Waiting for STOP condition (SSR) via slave callback ...\r\n");
    if (xSemaphoreTake(xSlaveStopSemaphore, pdMS_TO_TICKS(I2C_LOOPBACK_STOP_WAIT_MS)) == pdTRUE)
    {
        printf("[SLAVE] STOP condition received (SSR), last event = %d\r\n", (int)last_slave_event);

        phase1_pass = master_write_ok;
        for (uint32_t i = 0; i < I2C_LOOPBACK_TEST_LEN; i++)
        {
            bool byte_ok = (slave_rx_buf[i] == master_write_bytes[i]);
            printf("[SLAVE] RX byte[%u] = 0x%02X (expected 0x%02X) -> %s\r\n",
                   i, slave_rx_buf[i], master_write_bytes[i], byte_ok ? "PASS" : "FAIL");
            if (!byte_ok)
            {
                phase1_pass = false;
            }
        }

        if (phase1_pass)
        {
            printf(">>> PHASE 1 (master write / slave receive): PASS <<<\r\n");
        }
        else
        {
            printf(">>> PHASE 1 (master write / slave receive): FAIL <<<\r\n");
            overall_pass = false;
        }
    }
    else
    {
        printf("[SLAVE] ERROR: Timed out waiting for STOP condition after %u ms.\r\n", (unsigned)I2C_LOOPBACK_STOP_WAIT_MS);
        overall_pass = false;
    }

    if (phase1_pass)
    {
        /* ===================== PHASE 2: slave transmit / master read ===================== */
        printf("---------------------------------------------------\r\n");
        printf("PHASE 2: SLAVE TRANSMIT -> MASTER READ\r\n");
        printf("---------------------------------------------------\r\n");

        for (uint32_t i = 0; i < I2C_LOOPBACK_TEST_LEN; i++)
        {
            printf("[SLAVE] TX byte[%u] (pre-loaded) = 0x%02X\r\n", i, slave_tx_bytes[i]);
        }

        last_slave_event = (i2c_master_event_t)0;

        printf("[MASTER] Issuing R_I2C_Read() of %d bytes from address 0x%02X ...\r\n", I2C_LOOPBACK_TEST_LEN, I2C_LOOPBACK_SLAVE_ADDR);
        memset(master_read_buf, 0, sizeof(master_read_buf));
        ret = R_I2C_Read(&g_i2c_master_ctrl, master_read_buf, sizeof(master_read_buf), false);
        if (ret != 0)
        {
            printf("[MASTER] ERROR: R_I2C_Read failed (ret=%d)\r\n", ret);
            overall_pass = false;
        }
        else
        {
            printf("[MASTER] Read complete, STOP condition observed.\r\n");

            /* Wait for the slave ISR to signal STOP on its side too. */
            if (xSemaphoreTake(xSlaveStopSemaphore, pdMS_TO_TICKS(I2C_LOOPBACK_STOP_WAIT_MS)) != pdTRUE)
            {
                printf("[SLAVE] WARNING: Did not observe STOP event on slave side after master read.\r\n");
            }

            bool phase2_pass = true;
            for (uint32_t i = 0; i < I2C_LOOPBACK_TEST_LEN; i++)
            {
                bool byte_ok = (master_read_buf[i] == slave_tx_bytes[i]);
                printf("[MASTER] RX byte[%u] = 0x%02X (expected 0x%02X) -> %s\r\n",
                       i, master_read_buf[i], slave_tx_bytes[i], byte_ok ? "PASS" : "FAIL");
                if (!byte_ok)
                {
                    phase2_pass = false;
                }
            }

            if (phase2_pass)
            {
                printf(">>> PHASE 2 (slave transmit / master read): PASS <<<\r\n");
            }
            else
            {
                printf(">>> PHASE 2 (slave transmit / master read): FAIL <<<\r\n");
                overall_pass = false;
            }
        }
    }
    else
    {
        printf("[TEST] Phase 2 skipped because phase 1 did not pass.\r\n");
    }

    if (phase1_pass)
    {
        /* ===================== PHASE 3: DMA write / DMA read ===================== */
        bool poll_pass = prvI2CDmaRun(&g_i2c_master_ctrl, &g_i2c_slave_ctrl, false);
        bool irq_pass  = prvI2CDmaRun(&g_i2c_master_ctrl, &g_i2c_slave_ctrl, true);

        printf("I2C DMA test summary: polling %s, interrupt %s\r\n",
               poll_pass ? "PASSED" : "FAILED", irq_pass ? "PASSED" : "FAILED");
        if (!(poll_pass && irq_pass))
        {
            overall_pass = false;
        }
    }

    /* ---- Cleanup. ---- */
    R_I2C_Close(&g_i2c_master_ctrl);
    printf("[MASTER] I2C%d closed.\r\n", I2C_LOOPBACK_MASTER_CHANNEL);
    R_I2C_Close(&g_i2c_slave_ctrl);
    printf("[SLAVE] I2C%d slave closed.\r\n", I2C_LOOPBACK_SLAVE_CHANNEL);

    vSemaphoreDelete(xSlaveStopSemaphore);

    printf("===================================================\r\n");
    if (overall_pass)
    {
        printf(">>> OVERALL RESULT: PASS <<<\r\n");
    }
    else
    {
        printf(">>> OVERALL RESULT: FAIL <<<\r\n");
    }
    printf("===================================================\r\n");

    for( ;; )
    {
        vTaskDelay(1000);
    }
}

/*-----------------------------------------------------------*/

static void prvI2CPrintBuf(const char *name, const uint8_t *buf)
{
    printf("%s (%u of %u bytes):", name, (unsigned int)I2C_DMA_PRINT_LEN, (unsigned int)I2C_DMA_TEST_LEN);
    for (uint32_t i = 0; i < I2C_DMA_PRINT_LEN; i++)
    {
        printf("%s%02X ", ((i % 16U) == 0U) ? "\r\n  " : "", buf[i]);
    }
    printf("\r\n");
}

/*
 * I2C DMA test, polling or interrupt mode:
 *   a) master R_I2C_Write() (DMA) of I2C_DMA_TEST_LEN bytes, slave receives them
 *   b) slave transmits I2C_DMA_TEST_LEN bytes, master R_I2C_Read() (DMA)
 * Returns true when both data blocks match.
 */
static bool prvI2CDmaRun(i2c_instance_ctrl_t *p_master, i2c_instance_ctrl_t *p_slave, bool use_irq)
{
    static uint8_t dma_write_bytes[I2C_DMA_TEST_LEN] __attribute__((aligned(64)));
    static uint8_t dma_read_buf[I2C_DMA_TEST_LEN]    __attribute__((aligned(64)));
    static uint8_t slave_dma_rx[I2C_DMA_TEST_LEN]    __attribute__((aligned(64)));
    static uint8_t slave_dma_tx[I2C_DMA_TEST_LEN]    __attribute__((aligned(64)));
    bool pass = true;
    uint32_t mismatches;
    int ret;

    /* The DMA mode is part of the configuration: re-open the master with dma_enable (kept by the driver, so static). */
    static i2c_master_cfg_t dma_cfg;
    dma_cfg = (i2c_master_cfg_t)
    {
        .channel       = I2C_LOOPBACK_MASTER_CHANNEL,
        .rate          = I2C_MASTER_RATE_FAST,
        .slave         = I2C_LOOPBACK_SLAVE_ADDR,
        .addr_mode     = I2C_MASTER_ADDR_MODE_7BIT,
        .p_callback    = NULL,
        .p_context     = p_master,
        .dmac_instance = DMAC_SYS1,
        .dmac_channel  = DMAC_CHANNEL_1,
        .dma_enable    = true,
        .dma_irq       = use_irq,
    };
    (void)R_I2C_Close(p_master);
    if (R_I2C_Open(p_master, &dma_cfg) != 0)
    {
        printf("[MASTER] ERROR: R_I2C_Open (DMA) failed\r\n");
        return false;
    }

    printf("---------------------------------------------------\r\n");
    printf("PHASE 3: I2C DMA TEST, %s mode, %u bytes\r\n", use_irq ? "INTERRUPT" : "POLLING", (unsigned int)I2C_DMA_TEST_LEN);
    printf("---------------------------------------------------\r\n");

    for (uint32_t i = 0; i < I2C_DMA_TEST_LEN; i++)
    {
        dma_write_bytes[i] = (uint8_t)((i * 7U) + 0x11U);
        slave_dma_tx[i]    = (uint8_t)((i * 13U) + 0xA0U);
        slave_dma_rx[i]    = 0U;
        dma_read_buf[i]    = 0U;
    }

    /* a) master DMA write -> slave receive */
    (void)R_I2C_SlaveBufferSet(p_slave, slave_dma_rx, sizeof(slave_dma_rx), slave_dma_tx, sizeof(slave_dma_tx));
    (void)xSemaphoreTake(xSlaveStopSemaphore, 0);
    prvI2CPrintBuf("[MASTER] TX", dma_write_bytes);

    ret = R_I2C_Write(p_master, dma_write_bytes, I2C_DMA_TEST_LEN, false);
    printf("[MASTER] R_I2C_Write (DMA): %s (%d)\r\n", (ret == 0) ? "OK" : "FAILED", ret);
    if (ret != 0)
    {
        prvI2CPrintBuf("[SLAVE] RX (after failed write)", slave_dma_rx);
        pass = false;
    }
    else if (xSemaphoreTake(xSlaveStopSemaphore, pdMS_TO_TICKS(I2C_LOOPBACK_STOP_WAIT_MS)) != pdTRUE)
    {
        printf("[SLAVE] ERROR: no STOP after DMA write\r\n");
        pass = false;
    }
    else
    {
        mismatches = 0U;
        for (uint32_t i = 0; i < I2C_DMA_TEST_LEN; i++)
        {
            if (slave_dma_rx[i] != dma_write_bytes[i])
            {
                if (mismatches == 0U)
                {
                    printf("[SLAVE] first mismatch at %u: rx=0x%02X expected=0x%02X\r\n",
                           (unsigned int)i, slave_dma_rx[i], dma_write_bytes[i]);
                }
                mismatches++;
            }
        }
        prvI2CPrintBuf("[SLAVE] RX", slave_dma_rx);
        printf("[SLAVE] DMA write data: %s (%u mismatches)\r\n", (mismatches == 0U) ? "PASS" : "FAIL", (unsigned int)mismatches);
        pass = pass && (mismatches == 0U);
    }

    /* b) slave transmit -> master DMA read */
    (void)R_I2C_SlaveBufferSet(p_slave, slave_dma_rx, sizeof(slave_dma_rx), slave_dma_tx, sizeof(slave_dma_tx));
    (void)xSemaphoreTake(xSlaveStopSemaphore, 0);

    ret = R_I2C_Read(p_master, dma_read_buf, I2C_DMA_TEST_LEN, false);
    printf("[MASTER] R_I2C_Read (DMA): %s (%d)\r\n", (ret == 0) ? "OK" : "FAILED", ret);
    if (ret != 0)
    {
        prvI2CPrintBuf("[SLAVE] TX", slave_dma_tx);
        prvI2CPrintBuf("[MASTER] RX (after failed read)", dma_read_buf);
        pass = false;
    }
    else
    {
        (void)xSemaphoreTake(xSlaveStopSemaphore, pdMS_TO_TICKS(I2C_LOOPBACK_STOP_WAIT_MS));
        mismatches = 0U;
        for (uint32_t i = 0; i < I2C_DMA_TEST_LEN; i++)
        {
            if (dma_read_buf[i] != slave_dma_tx[i])
            {
                if (mismatches == 0U)
                {
                    printf("[MASTER] first mismatch at %u: rx=0x%02X expected=0x%02X\r\n",
                           (unsigned int)i, dma_read_buf[i], slave_dma_tx[i]);
                }
                mismatches++;
            }
        }
        prvI2CPrintBuf("[SLAVE] TX", slave_dma_tx);
        prvI2CPrintBuf("[MASTER] RX", dma_read_buf);
        printf("[MASTER] DMA read data: %s (%u mismatches)\r\n", (mismatches == 0U) ? "PASS" : "FAIL", (unsigned int)mismatches);
        pass = pass && (mismatches == 0U);
    }

    printf(">>> PHASE 3 (I2C DMA %s): %s <<<\r\n", use_irq ? "interrupt" : "polling", pass ? "PASS" : "FAIL");
    return pass;
}

static void i2cSlaveLoopbackCallback(i2c_master_callback_args_t *p_args)
{
    last_slave_event = p_args->event;

    if (p_args->event == I2C_SLAVE_EVENT_STOP)
    {
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        xSemaphoreGiveFromISR(xSlaveStopSemaphore, &xHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/*-----------------------------------------------------------*/

int printf_raw(const char *format, ...);

void vMainAssertCalled( const char *pcFileName, uint32_t ulLineNumber )
{
    /* Don't use printf as it uses FreeRTOS resources */
    printf_raw("ASSERT!  Line %d of file %s\n", ulLineNumber, pcFileName);
    taskENTER_CRITICAL();
    for( ;; );
}

void vDeleteCallingTask( void )
{
     vTaskDelete( NULL );
}
