/**
 ******************************************************************************
 * @file    main.c
 * @brief   KR260 Application Entry Point
 *
 * @details Replaces lwip_echo_server main.c.
 *          Creates main thread and starts FreeRTOS scheduler.
 *          Mirrors echo server pattern — only application logic changes.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "APL_CTRL.h"
#include "xil_printf.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Main thread stack size — matches echo server */
#define MAIN_THREAD_STACK_SIZE          (1024u)

/*============================================================================
 * MAIN ENTRY POINT
 *===========================================================================*/

/**
 * @brief  Application entry point.
 *         Creates main thread and starts FreeRTOS scheduler.
 *         Never returns.
 */
int main(void)
{
    xil_printf("\r\n\r\n");
    xil_printf("========================================\r\n");
    xil_printf("  KR260 Embedded Application Starting  \r\n");
    xil_printf("========================================\r\n");

    /* Create main thread — matches echo server pattern */
    sys_thread_new("main_thrd",
                   APL_CTRL_MainThread,
                   D_NULL,
                   MAIN_THREAD_STACK_SIZE,
                   DEFAULT_THREAD_PRIO);

    /* Start FreeRTOS scheduler — never returns */
    vTaskStartScheduler();

    /* Should never reach here */
    while (D_TRUE)
    {
        /* Trap */
    }

    return 0;
}
