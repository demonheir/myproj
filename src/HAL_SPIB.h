/**
 ******************************************************************************
 * @file    HAL_SPIB.h
 * @brief   HAL SPI-B — Public Interface (PMOD2)
 *
 * @details Exposes public API for raw AXI register access to the
 *          PL Custom SPI-B IP core connected to PMOD2.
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

#ifndef HAL_SPIB_H
#define HAL_SPIB_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the SPI-B AXI interface.
 *         Validates base address and sets SPI-B IP to known state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_SPIB_Init(void);

/**
 * @brief  Reads a register from the PL Custom SPI-B IP via AXI.
 *
 * @param  paramu8RegAddr    Register address to read (0x00 - 0xFF)
 * @param  parampu32Data     Pointer to store the read value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Data is NULL
 *                           D_ERR_HAL(ERR_HAL_INVALID_REG) if addr out of range
 *                           D_ERR_HAL(ERR_HAL_AXI_TIMEOUT) on AXI timeout
 */
EStatus HAL_SPIB_ReadReg(const U8   paramu8RegAddr,
                               U32 *parampu32Data);

/**
 * @brief  Writes a register to the PL Custom SPI-B IP via AXI.
 *
 * @param  paramu8RegAddr    Register address to write (0x00 - 0xFF)
 * @param  paramu32Data      Data value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_INVALID_REG) if addr out of range
 *                           D_ERR_HAL(ERR_HAL_AXI_TIMEOUT) on AXI timeout
 */
EStatus HAL_SPIB_WriteReg(const U8  paramu8RegAddr,
                          const U32 paramu32Data);

/**
 * @brief  Reads the SPI-B IP status register.
 *
 * @param  parampu32Status   Pointer to store status register value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Status is NULL
 */
EStatus HAL_SPIB_GetStatus(U32 *parampu32Status);

/**
 * @brief  Resets the SPI-B IP core to its default state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_SPIB_Reset(void);

#endif /* HAL_SPIB_H */