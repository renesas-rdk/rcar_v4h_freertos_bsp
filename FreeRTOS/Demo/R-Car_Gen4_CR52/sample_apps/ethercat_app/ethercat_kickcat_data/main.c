/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/* CR52 FreeRTOS main task and hooks: starts the KickCAT EtherCAT master runner (kc_run). */
#include <stdint.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "serial/r_serial.h"
#include "ethercat_kickcat/ethercat_kickcat_mac.h"

#define MAIN_TASK_PRIORITY    (configTIMER_TASK_PRIORITY + 1)
#define MAIN_TASK_STACK_SIZE  (configMINIMAL_STACK_SIZE * 32U)

static StaticTask_t xMainTaskTCB;
static StackType_t uxMainTaskStack[MAIN_TASK_STACK_SIZE];

static void prvMainTask(void *p)
{
    (void)p;
    vTaskDelay(pdMS_TO_TICKS(1500));
    kc_marker();
    (void)kc_run();
    kc_put("=== CR52 KickCAT COMPLETE ===\n");
    kc_marker();
    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        kc_marker();
    }
}

int main(void)
{
    (void)R_SERIAL_PortInit(HSCIF1);
    kc_put("=== CR52 KickCAT master (polling AVB0) ===\n");
    kc_marker();
    if (xTaskCreateStatic(prvMainTask, "KC", MAIN_TASK_STACK_SIZE, NULL, MAIN_TASK_PRIORITY,
                          uxMainTaskStack, &xMainTaskTCB) == NULL)
    {
        kc_put("ERROR: xTaskCreateStatic failed\n");
        for (;;) {}
    }
    vTaskStartScheduler();
    for (;;) {}
}

void vMainAssertCalled(const char *f, uint32_t l) { (void)f; (void)l; kc_put("ERROR: vMainAssertCalled\n"); taskENTER_CRITICAL(); for (;;) {} }
void vApplicationMallocFailedHook(void) { kc_put("ERROR: malloc failed\n"); portDISABLE_INTERRUPTS(); for (;;) {} }
void vApplicationStackOverflowHook(TaskHandle_t t, char *n) { (void)t; (void)n; kc_put("ERROR: task stack overflow\n"); portDISABLE_INTERRUPTS(); for (;;) {} }
void vDeleteCallingTask(void) { vTaskDelete(NULL); }
