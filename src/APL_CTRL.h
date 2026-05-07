/**
 ******************************************************************************
 * @file    APL_CTRL.h
 * @brief   APL System Control — Public Interface
 *
 * @details Exposes system initialization and startup sequence.
 *          Initializes all layers in correct dependency order:
 *          ERR → HAL → SVC → DAL → APL_COMM → APL_TASK → Scheduler
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef APL_CTRL_H
#define APL_CTRL_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"
#include "HAL_SPIA.h"
#include "HAL_SPIB.h"
#include "HAL_I2CC.h"
#include "HAL_PMBX.h"
#include "HAL_DMAX.h"
#include "HAL_STRG.h"
#include "SVC_PRPH.h"
#include "SVC_FWMG.h"
#include "DAL_PACK.h"
#include "DAL_DATA.h"
#include "APL_COMM.h"
#include "APL_TASK.h"

/* FreeRTOS */
#include "FreeRTOS.h"
#include "task.h"

/* LWIP */
#include "lwip/init.h"
#include "netif/xadapter.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Top level system initialization.
 *         Initializes all layers in correct order.
 *         Called from network_thread before task scheduler runs.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK if all layers initialized
 *                  First error encountered if any init fails
 */
EStatus APL_CTRL_Init(void);

/**
 * @brief  Network thread function — matches lwip_echo_server pattern.
 *         Sets up Ethernet interface, IP address, starts LWIP.
 *         Creates xemacif_input_thread and starts CmdHandler.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_CTRL_NetworkThread(void *pvArgs);

/**
 * @brief  Main thread function — entry point after scheduler starts.
 *         Initializes LWIP, creates network thread.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_CTRL_MainThread(void *pvArgs);

#endif /* APL_CTRL_H */
