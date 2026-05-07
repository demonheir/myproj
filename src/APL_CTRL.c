/**
 ******************************************************************************
 * @file    APL_CTRL.c
 * @brief   APL System Control — Implementation
 *
 * @details Implements system startup following lwip_echo_server pattern.
 *          Layer init order:
 *          ERR_HAND_Init → HAL_xxx_Init → SVC_xxx_Init →
 *          DAL_xxx_Init → APL_COMM_Init → APL_TASK_CreateAll
 *
 * @note    No extern variables. All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "APL_CTRL.h"
#include "xil_printf.h"
#include "platform_config.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Network thread stack size */
#define APL_CTRL_NW_THREAD_STACK        (1024u)

/** @brief xemacif input thread stack size */
#define APL_CTRL_EMAC_THREAD_STACK      (1024u)

/** @brief Default thread priority — matches echo server */
#define APL_CTRL_DEFAULT_PRIO           (DEFAULT_THREAD_PRIO)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

/** @brief LWIP network interface — matches echo server pattern */
static struct netif gstServerNetif;

/** @brief Last system init error code */
static EStatus gCTRL_eLastInitError = ERR_STATUS_OK;

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Top level system initialization — all layers in correct order.
 */
EStatus APL_CTRL_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    /* ── Step 1: ERR Layer ── */
    eStatus = ERR_HAND_Init();

    if (D_IS_ERR(eStatus))
    {
        xil_printf("ERR_HAND_Init failed: 0x%08X\r\n", eStatus);
        gCTRL_eLastInitError = eStatus;
    }

    /* ── Step 2: HAL Layer — all peripherals ── */
    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_SPIA_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_SPIA_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_SPIB_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_SPIB_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_I2CC_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_I2CC_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_PMBX_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_PMBX_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_DMAX_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_DMAX_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_STRG_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("HAL_STRG_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    /* ── Step 3: SVC Layer ── */
    if (D_IS_OK(eStatus))
    {
        eStatus = SVC_PRPH_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("SVC_PRPH_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = SVC_FWMG_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("SVC_FWMG_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    /* ── Step 4: DAL Layer ── */
    if (D_IS_OK(eStatus))
    {
        eStatus = DAL_PACK_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("DAL_PACK_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = DAL_DATA_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("DAL_DATA_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    /* ── Step 5: APL_COMM — TCP socket setup ── */
    if (D_IS_OK(eStatus))
    {
        eStatus = APL_COMM_Init();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("APL_COMM_Init failed: 0x%08X\r\n", eStatus);
        }
    }

    /* ── Step 6: APL_TASK — create all FreeRTOS tasks ── */
    if (D_IS_OK(eStatus))
    {
        eStatus = APL_TASK_CreateAll();
        if (D_IS_ERR(eStatus))
        {
            xil_printf("APL_TASK_CreateAll failed: 0x%08X\r\n", eStatus);
        }
    }

    if (D_IS_OK(eStatus))
    {
        xil_printf("KR260 System Init Complete\r\n");
        xil_printf("Waiting for GUI connection on port %d\r\n",
                   LWIP_SERVER_PORT);
    }
    else
    {
        gCTRL_eLastInitError = eStatus;
        xil_printf("KR260 System Init FAILED: 0x%08X\r\n", eStatus);
    }

    return eStatus;
}

/**
 * @brief  Network thread — mirrors lwip_echo_server network_thread().
 */
void APL_CTRL_NetworkThread(void *pvArgs)
{
    struct netif *pstNetif = D_NULL;
    ip_addr_t     stIpAddr;
    ip_addr_t     stNetmask;
    ip_addr_t     stGw;

    /* MAC address — same as echo server */
    unsigned char au8Mac[] = { 0x00u, 0x0Au, 0x35u, 0x00u, 0x01u, 0x02u };

    D_UNUSED(pvArgs);

    pstNetif = &gstServerNetif;

    /* Static IP — 192.168.1.10 / 255.255.255.0 / gw 192.168.1.1 */
    IP4_ADDR(&stIpAddr,  192u, 168u, 1u, 10u);
    IP4_ADDR(&stNetmask, 255u, 255u, 255u, 0u);
    IP4_ADDR(&stGw,      192u, 168u, 1u, 1u);

    xil_printf("Board IP:  192.168.1.10\r\n");
    xil_printf("Netmask:   255.255.255.0\r\n");
    xil_printf("Gateway:   192.168.1.1\r\n");
    xil_printf("TCP Port:  %d\r\n", LWIP_SERVER_PORT);

    /* Add network interface — matches echo server xemac_add() call */
    if (!xemac_add(pstNetif,
                   &stIpAddr,
                   &stNetmask,
                   &stGw,
                   au8Mac,
                   PLATFORM_EMAC_BASEADDR))
    {
        xil_printf("Error adding network interface\r\n");
        vTaskDelete(D_NULL);
        return;
    }

    /* Set as default interface and bring up */
    netif_set_default(pstNetif);
    netif_set_up(pstNetif);

    /* Start LWIP packet pump — required for LWIP operation */
    sys_thread_new("xemacif_input_thread",
                   (void(*)(void*))xemacif_input_thread,
                   pstNetif,
                   APL_CTRL_EMAC_THREAD_STACK,
                   APL_CTRL_DEFAULT_PRIO);

    /* Initialize all layers and start tasks */
    APL_CTRL_Init();

    /* Network thread done — delete self */
    vTaskDelete(D_NULL);
}

/**
 * @brief  Main thread — entry point, initializes LWIP, creates network thread.
 */
void APL_CTRL_MainThread(void *pvArgs)
{
    D_UNUSED(pvArgs);

    /* Initialize LWIP stack — must be first */
    lwip_init();

    /* Create network thread — matches echo server pattern */
    sys_thread_new("NW_THRD",
                   APL_CTRL_NetworkThread,
                   D_NULL,
                   APL_CTRL_NW_THREAD_STACK,
                   APL_CTRL_DEFAULT_PRIO);

    /* Main thread done — delete self */
    vTaskDelete(D_NULL);
}