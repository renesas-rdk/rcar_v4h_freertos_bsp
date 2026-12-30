/*
 * SPDX-License-Identifier: MIT
 */

#include "FreeRTOS.h"
#include "task.h"
#include "interrupts.h"
#include "stdio.h"

#include "pfc/r_pfc_api.h"
#include "device_tree.h"
#include "board_cfg.h"
#include "spi/r_spi.h"

#define main_SPI_TASK_PRIORITY        ( tskIDLE_PRIORITY + 1 )
#define SPI_APP_SIZE (configMINIMAL_STACK_SIZE * 2)

/* Hardware CAN-FD channels used by the test. V4H_WHITEHAWK / V4H_SPARROWHAWK come from -DBSP_BOARD=... in CMake. */
#if defined(V4H_WHITEHAWK)
#define SPI_APP_CH                  2U
#elif defined(V4H_SPARROWHAWK)
#define SPI_APP_CH                  0U
#endif

static void prvSetupHardware( void );
static void prvSPITask( void *pvParameters );
static void prvSPIDmaTest( void );

int main( void )
{
    prvSetupHardware();
    xTaskCreate( prvSPITask, "prvSPITask", SPI_APP_SIZE, NULL, main_SPI_TASK_PRIORITY, NULL );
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

    /*
     * pfcInitModules() only performs pin muxing (GPSR/IPSR). It does NOT
     * enable peripheral module clocks or release module resets, so that
     * must be done separately, driven by the same module config list.
     */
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

static void prvSPITask( void *pvParameters )
{
    spi_status_t status;
    const uint8_t tx_data[4] = { 0x10U, 0x20U, 0x30U, 0x40U };
    uint8_t rx_data[4] = { 0U };
    const spi_config_t cfg =
    {
        .frequency_hz = 1000000U,
        .mode = SPI_MODE_0,
        .bits_per_word = SPI_BITS_PER_WORD_8,
        .bit_order = SPI_BIT_ORDER_MSB_FIRST,
        .chip_select = 0U,
        .chip_select_polarity = SPI_CS_ACTIVE_LOW,
    };

    (void)pvParameters;

    printf("SPI app start\r\n");

    status = R_SPI_Open(SPI_APP_CH, &cfg);

    if (status != SPI_SUCCESS)
    {
        printf("SPI Open failed: %d\r\n", status);
        vTaskDelete(NULL);
    }

    status = R_SPI_WriteRead(SPI_APP_CH, tx_data, rx_data, sizeof(tx_data), 100U);
    if (status != SPI_SUCCESS)
    {
        printf("SPI transfer failed: %d\r\n", status);
    }
    else
    {
        bool buffers_match = true;

        printf("SPI transfer OK\r\n");
        printf("TX: ");
        for (size_t i = 0; i < sizeof(tx_data); i++)
        {
            printf("%02X ", tx_data[i]);
        }
        printf("\r\nRX: ");
        for (size_t i = 0; i < sizeof(tx_data); i++)
        {
            printf("%02X ", rx_data[i]);

            if (rx_data[i] != tx_data[i])
            {
                buffers_match = false;
            }
        }
        printf("\r\n");

        if (buffers_match)
        {
            printf("SPI TX/RX buffers are the same\r\n");
        }
        else
        {
            printf("SPI TX/RX buffers are different\r\n");
        }
    }

    prvSPIDmaTest();

    status = R_SPI_Close(SPI_APP_CH);
    if (status != SPI_SUCCESS)
    {
        printf("SPI Close failed: %d\r\n", status);
    }

    for (;;) {
        vTaskDelay(1000);
    }
}

/*
 * DMA test case: the same R_SPI_Write / R_SPI_Read / R_SPI_WriteRead calls,
 * but the channel is opened with dma_enable = true so the DMAC moves the data.
 * Like the PIO test above, MOSI is expected to be wired to MISO (loopback),
 * so the data received by the write + read transfer must equal the data sent.
 */
#define SPI_DMA_TEST_LEN    4096U
#define SPI_DMA_PRINT_LEN   32U     /* number of bytes of each buffer printed */

static void prvPrintBuf(const char *name, const uint8_t *buf)
{
    size_t i;

    printf("%s (first %u of %u bytes):", name, (unsigned int)SPI_DMA_PRINT_LEN, (unsigned int)SPI_DMA_TEST_LEN);
    for (i = 0U; i < SPI_DMA_PRINT_LEN; i++)
    {
        if ((i % 16U) == 0U)
        {
            printf("\r\n  ");
        }
        printf("%02X ", buf[i]);
    }
    printf("\r\n");
}

static uint8_t s_dma_tx[SPI_DMA_TEST_LEN] __attribute__((aligned(64)));
static uint8_t s_dma_rx[SPI_DMA_TEST_LEN] __attribute__((aligned(64)));

static bool prvSPIDmaRun( bool use_irq )
{
    spi_status_t status;
    bool pass = true;
    size_t i;
    const spi_config_t dma_cfg =
    {
        .frequency_hz = 1000000U,
        .mode = SPI_MODE_0,
        .bits_per_word = SPI_BITS_PER_WORD_8,
        .bit_order = SPI_BIT_ORDER_MSB_FIRST,
        .chip_select = 0U,
        .chip_select_polarity = SPI_CS_ACTIVE_LOW,
        .dma_enable = true,
        .dma_irq = use_irq,
        .dma_instance = DMAC_SYS1,
        .dma_tx_channel = DMAC_CHANNEL_14,
        .dma_rx_channel = DMAC_CHANNEL_15,
    };

    printf("---- SPI DMA test, %s mode ----\r\n", use_irq ? "INTERRUPT" : "POLLING");

    /* Re-open the channel in DMA mode. */
    (void)R_SPI_Close(SPI_APP_CH);
    status = R_SPI_Open(SPI_APP_CH, &dma_cfg);
    if (status != SPI_SUCCESS)
    {
        printf("SPI DMA open failed: %d\r\n", status);
        return false;
    }

    for (i = 0U; i < SPI_DMA_TEST_LEN; i++)
    {
        s_dma_tx[i] = (uint8_t)((i * 31U) + (i >> 8));
        s_dma_rx[i] = 0U;
    }

    prvPrintBuf("DMA TX", s_dma_tx);

    /* 1. Write with DMA */
    status = R_SPI_Write(SPI_APP_CH, s_dma_tx, SPI_DMA_TEST_LEN, 100U);
    printf("SPI DMA write: %s (%d)\r\n", (status == SPI_SUCCESS) ? "OK" : "FAILED", status);
    pass = pass && (status == SPI_SUCCESS);

    /* 2. Read with DMA (dummy data is clocked out) */
    status = R_SPI_Read(SPI_APP_CH, s_dma_rx, SPI_DMA_TEST_LEN, 100U);
    printf("SPI DMA read: %s (%d)\r\n", (status == SPI_SUCCESS) ? "OK" : "FAILED", status);
    pass = pass && (status == SPI_SUCCESS);
    prvPrintBuf("DMA read RX (dummy data clocked out, expect loopback of zeros)", s_dma_rx);

    for (i = 0U; i < SPI_DMA_TEST_LEN; i++)
    {
        s_dma_rx[i] = 0U;
    }

    /* 3. Write + read with DMA, compare in loopback */
    status = R_SPI_WriteRead(SPI_APP_CH, s_dma_tx, s_dma_rx, SPI_DMA_TEST_LEN, 100U);
    printf("SPI DMA write+read: %s (%d)\r\n", (status == SPI_SUCCESS) ? "OK" : "FAILED", status);
    prvPrintBuf("DMA TX", s_dma_tx);
    prvPrintBuf("DMA RX", s_dma_rx);
    if (status == SPI_SUCCESS)
    {
        for (i = 0U; i < SPI_DMA_TEST_LEN; i++)
        {
            if (s_dma_rx[i] != s_dma_tx[i])
            {
                printf("SPI DMA mismatch at %u: tx=%02X rx=%02X\r\n",
                       (unsigned int)i, s_dma_tx[i], s_dma_rx[i]);
                pass = false;
                break;
            }
        }
    }
    else
    {
        pass = false;
    }

    printf("SPI DMA %s test %s\r\n", use_irq ? "interrupt" : "polling", pass ? "PASSED" : "FAILED");
    return pass;
}

static void prvSPIDmaTest( void )
{
    bool poll_pass = prvSPIDmaRun(false);
    bool irq_pass  = prvSPIDmaRun(true);

    printf("SPI DMA test summary: polling %s, interrupt %s\r\n",
           poll_pass ? "PASSED" : "FAILED", irq_pass ? "PASSED" : "FAILED");
    printf("SPI DMA test %s\r\n", (poll_pass && irq_pass) ? "PASSED" : "FAILED");
}
