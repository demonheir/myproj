/**
 ******************************************************************************
 * @file    HAL_PMBX.h
 * @brief   HAL PMBus — Public Interface (PMOD4)
 *
 * @details Exposes public API for raw AXI register access to the
 *          PL Custom PMBus IP core connected to PMOD4 (TPS546E25).
 *          No protocol knowledge. No business logic.
 *          Pure hardware register read/write only.
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef HAL_PMBX_H
#define HAL_PMBX_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the PMBus AXI interface.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_PMBX_Init(void);

/**
 * @brief  Reads a register from PMBus device via PL Custom PMBus IP.
 *
 * @param  paramu8DevAddr    7-bit PMBus device address
 * @param  paramu8CmdCode    PMBus command code (register address)
 * @param  parampu8Data      Pointer to store read byte
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu8Data is NULL
 *                           D_ERR_HAL(ERR_HAL_PMBUS_NACK) on NACK
 *                           D_ERR_HAL(ERR_HAL_PMBUS_TIMEOUT) on timeout
 */
EStatus HAL_PMBX_ReadReg(const U8  paramu8DevAddr,
                         const U8  paramu8CmdCode,
                               U8 *parampu8Data);

/**
 * @brief  Writes a register to PMBus device via PL Custom PMBus IP.
 *
 * @param  paramu8DevAddr    7-bit PMBus device address
 * @param  paramu8CmdCode    PMBus command code (register address)
 * @param  paramu8Data       Byte value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_PMBUS_NACK) on NACK
 *                           D_ERR_HAL(ERR_HAL_PMBUS_TIMEOUT) on timeout
 */
EStatus HAL_PMBX_WriteReg(const U8 paramu8DevAddr,
                          const U8 paramu8CmdCode,
                          const U8 paramu8Data);

/**
 * @brief  Reads the PMBus IP status register.
 *
 * @param  parampu32Status   Pointer to store status register value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Status is NULL
 */
EStatus HAL_PMBX_GetStatus(U32 *parampu32Status);

/**
 * @brief  Resets the PMBus IP core to its default state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_PMBX_Reset(void);

#endif /* HAL_PMBX_H */