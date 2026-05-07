/**
 ******************************************************************************
 * @file    HAL_SPIA.h
 * @brief   HAL SPI-A — Public Interface (PMOD1)
 *
 * @details Exposes public API for raw AXI register access to the
 *          PL Custom SPI-A IP core connected to PMOD1.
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

#ifndef HAL_SPIA_H
#define HAL_SPIA_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the SPI-A AXI interface.
 *         Validates base address and sets SPI-A IP to known state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_SPIA_Init(void);

/**
 * @brief  Reads a register from the PL Custom SPI-A IP via AXI.
 *
 * @param  paramu8RegAddr    Register address to read (0x00 - 0xFF)
 * @param  parampu32Data     Pointer to store the read value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Data is NULL
 *                           D_ERR_HAL(ERR_HAL_INVALID_REG) if addr out of range
 *                           D_ERR_HAL(ERR_HAL_AXI_TIMEOUT) on AXI timeout
 */
EStatus HAL_SPIA_ReadReg(const U8   paramu8RegAddr,
                               U32 *parampu32Data);

/**
 * @brief  Writes a register to the PL Custom SPI-A IP via AXI.
 *
 * @param  paramu8RegAddr    Register address to write (0x00 - 0xFF)
 * @param  paramu32Data      Data value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_INVALID_REG) if addr out of range
 *                           D_ERR_HAL(ERR_HAL_AXI_TIMEOUT) on AXI timeout
 */
EStatus HAL_SPIA_WriteReg(const U8  paramu8RegAddr,
                          const U32 paramu32Data);

/**
 * @brief  Reads the SPI-A IP status register.
 *         Used to check busy/ready state before a transfer.
 *
 * @param  parampu32Status   Pointer to store status register value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Status is NULL
 */
EStatus HAL_SPIA_GetStatus(U32 *parampu32Status);

/**
 * @brief  Resets the SPI-A IP core to its default state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_SPIA_Reset(void);

#endif /* HAL_SPIA_H */