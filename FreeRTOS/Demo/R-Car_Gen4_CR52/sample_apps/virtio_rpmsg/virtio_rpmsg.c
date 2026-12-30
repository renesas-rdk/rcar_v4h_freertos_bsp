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

/* Scheduler include files. */
#include "FreeRTOS.h"
#include "task.h"
#include "interrupts.h"

#include <stdlib.h>
#include "stdio.h"
#include "string.h"

#include "pfc/r_pfc_api.h"
#include "rcar_utils.h"

#include <openamp/open_amp.h>
#include <openamp/version.h>
#include <metal/alloc.h>
#include <metal/version.h>
#include <openamp/remoteproc.h>
#include <openamp/rpmsg_virtio.h>
#include "virtio/r_virtio.h"
#include "platform_rcar.h"
#include "rsc_table.h"
#include "device_memory_map.h"

#include "device_tree.h"

#define RPMSG_SERV_NAME             "rpmsg-client-sample"
#define VIRTIO_SERVICE_NAME         "rpmsg-client-sample"

#define rpmsg_TASK_PRIORITY         (tskIDLE_PRIORITY + 1)
#define TASK_STACK_SIZE             (configMINIMAL_STACK_SIZE * 20)

/** Set to 1 from CMake to print the BSP VirtIO driver start-up trace. */
#ifndef RPMSG_APP_TRACE
#define RPMSG_APP_TRACE             (0)
#endif

#ifndef RPMSG_APP_MFIS_CH
#define RPMSG_APP_MFIS_CH           (0)
#endif

#define RPMSG_FE_MSG_TO_SEND        (100)

bool    is_be_ready = false;

static int rpmsg_endpoint_fe_cb(struct rpmsg_endpoint *ept, void *data, size_t len,
                 uint32_t src, void *priv);
static void rpmsg_service_unbind(struct rpmsg_endpoint *ept);
static int rpmsg_endpoint_be_cb(struct rpmsg_endpoint *ept, void *data, size_t len,
                 uint32_t src, void *priv);
/*-----------------------------------------------------------*/

/*
 * Configure the hardware as necessary to run this demo.
 */
static void prvSetupHardware( void );

static void rpmsg_fe_comm_task( void *pvParameters );
static void rpmsg_be_comm_task( void *pvParameters );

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
/** Logging helper.  printf() is the FreeRTOS-aware console wrapper, so it
 *  must never be called from an ISR. */
#define LOG(...)                    (void)printf(__VA_ARGS__)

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

int main( void )
{
    /* Configure the hardware ready to run the demo. */
    prvSetupHardware();

    xTaskCreate(rpmsg_fe_comm_task, "RPMSG FE", TASK_STACK_SIZE, NULL, rpmsg_TASK_PRIORITY, NULL );
    xTaskCreate(rpmsg_be_comm_task, "RPMSG BE", TASK_STACK_SIZE, NULL, rpmsg_TASK_PRIORITY, NULL );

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

/*-----------------------------------------------------------*/

void vDeleteCallingTask( void )
{
    vTaskDelete( NULL );
}

/*-----------------------------------------------------------*/

static void rpmsg_fe_comm_task(void *pvParameters)
{
    /* Remove compiler warning about unused parameter. */
    ( void ) pvParameters;

    vTaskDelay(2000);

    printf("RPMSG FRONTEND\n");

    uintptr_t rsc_table_address;
    int rsc_size = 0;
    st_virtio_endpoint_t *lept = NULL;
    rsc_table_address = (uintptr_t)get_resource_table(RPMSG_APP_MFIS_CH, &rsc_size);

    /* Derive every address from the channel slice base, exactly as the back
     * end does in platform_create_proc(). */
    st_rsc_table_info_t rsc_table = {
        .rsc_mem_pa         = rsc_table_address,
        .rsc_mem_size       = (size_t)rsc_size,
        .vring_mem_pa       = rsc_table_address + VRING_TX_OFFSET,
        .vring_mem_offset   = VRING_RX_OFFSET   - VRING_TX_OFFSET,
        .shared_buf_pa      = rsc_table_address + RPMSG_BUF_OFFSET,
        .shared_buf_size    = RPMSG_BUF_SIZE,
    };

    st_virtio_instance_ctrl_t *virtio_inst = NULL;
    lept = ( struct rpmsg_endpoint * ) pvPortMalloc( sizeof( struct rpmsg_endpoint ) );
    if (lept == NULL)
    {
        printf("FE: out of heap allocating endpoint\n");
        vDeleteCallingTask();
        return;
    }
    printf("R_VIRTIO_FE_Create\n");

    virtio_inst = R_VIRTIO_FE_Create(RPMSG_APP_MFIS_CH, &rsc_table);
    if(virtio_inst != NULL)
    {
        int ret = R_VIRTIO_CreateEP(virtio_inst, lept, RPMSG_SERV_NAME, rpmsg_endpoint_fe_cb, rpmsg_service_unbind, NULL);
        if( ret == 0)
        {
            printf("FE R_VIRTIO_CreateEP success\n");
        }
        else {
            printf("FE R_VIRTIO_CreateEP failed\n");
            vDeleteCallingTask();
            return;
        }
    }
    else{
        printf("R_VIRTIO_FE_Create fail\n");
        vDeleteCallingTask();
        return;
    }

    while (!is_be_ready) {
        vTaskDelay(500);
    }

    printf("<---------- APP START ---------->\n");
    printf("FE rpmsg_send\n");
    char msg0[30] = {'\0'};
    for (int i = 0; i <RPMSG_FE_MSG_TO_SEND; i++)
    {
        snprintf(msg0, sizeof(msg0), "hello this is FE RPmsg id %d", i);
        rpmsg_send(lept, msg0, strlen(msg0));
        vTaskDelay(200);
    }
    
    printf("FE finished to send %d msg for BE\n", RPMSG_FE_MSG_TO_SEND);
    printf("<----------- APP END ----------->\n");

    for(;;) {
        vTaskDelay(5000);
        __asm__ volatile("nop");
    }
}

static int rpmsg_endpoint_fe_cb(struct rpmsg_endpoint *ept, void *data, size_t len,
			     uint32_t src, void *priv)
{
	char payload[RPMSG_BUFFER_SIZE];
    (void)priv;
    (void)src;

    memset(payload, 0, RPMSG_BUFFER_SIZE);
    memcpy(payload, data, len);

    printf("FE Incoming msg: %s\r\n", payload);

    return RPMSG_SUCCESS;
}

static void rpmsg_service_unbind(struct rpmsg_endpoint *ept)
{
	(void)ept;
}

static void rpmsg_be_comm_task(void *pvParameters)
{
    /* Remove compiler warning about unused parameter. */
    ( void ) pvParameters;

    vTaskDelay(1000);
    printf("\nRPMSG BACKEND\n");

    st_virtio_instance_ctrl_t *virtio_inst = NULL;
    st_virtio_endpoint_t *lept = ( struct rpmsg_endpoint * ) pvPortMalloc( sizeof( struct rpmsg_endpoint ) );

    if (lept == NULL)
    {
        printf("BE: out of heap allocating endpoint\n");
        vDeleteCallingTask();
        return;
    }

    printf("R_VIRTIO_BE_Create\n");
    virtio_inst = R_VIRTIO_BE_Create(RPMSG_APP_MFIS_CH);

    /* To avoid console conflict with R_VIRTIO_FE_Create() result*/
    vTaskDelay(100);

    if(virtio_inst != NULL)
    {
        int ret = R_VIRTIO_CreateEP(virtio_inst, lept, VIRTIO_SERVICE_NAME, rpmsg_endpoint_be_cb, rpmsg_service_unbind, NULL);
        if( ret == 0)
        {
            printf("BE R_VIRTIO_CreateEP success\n");
        }
        else
        {
            printf("BE R_VIRTIO_CreateEP failed\n");
            vDeleteCallingTask();
            return;
        }
    }
    else{
        printf("R_VIRTIO_BE_Create fail\n");
        vDeleteCallingTask();
        return;
    }

    /* Set ready flag for FE to start transmission */
    is_be_ready = true;

    for(;;) {
        vTaskDelay(5000);
        __asm__ volatile("nop");
    }
}

static int rpmsg_endpoint_be_cb(struct rpmsg_endpoint *ept, void *data, size_t len,
			     uint32_t src, void *priv)
{
	char payload[RPMSG_BUFFER_SIZE];
    (void)priv;
    (void)src;
    memset(payload, 0, RPMSG_BUFFER_SIZE);
    memcpy(payload, data, len);

    printf("BE Incoming msg: %s\r\n", payload);

    return RPMSG_SUCCESS;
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
