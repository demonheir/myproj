/**
 ******************************************************************************
 * @file    HAL_I2CC.h
 * @brief   HAL I2C — Public Interface (PMOD3)
 *
 * @details Exposes public API for raw AXI register access to the
 *          PL Custom I2C IP core connected to PMOD3 (ADP5589).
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

#ifndef HAL_I2CC_H
#define HAL_I2CC_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the I2C AXI interface.
 *         Configures PL Custom I2C IP to known state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_I2CC_Init(void);

/**
 * @brief  Reads a register from an I2C device via PL Custom I2C IP.
 *
 * @param  paramu8DevAddr    7-bit I2C device address
 * @param  paramu8RegAddr    Device register address to read
 * @param  parampu8Data      Pointer to store the read byte
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu8Data is NULL
 *                           D_ERR_HAL(ERR_HAL_I2C_NACK) on NACK
 *                           D_ERR_HAL(ERR_HAL_I2C_TIMEOUT) on timeout
 */
EStatus HAL_I2CC_ReadReg(const U8  paramu8DevAddr,
                         const U8  paramu8RegAddr,
                               U8 *parampu8Data);

/**
 * @brief  Writes a register to an I2C device via PL Custom I2C IP.
 *
 * @param  paramu8DevAddr    7-bit I2C device address
 * @param  paramu8RegAddr    Device register address to write
 * @param  paramu8Data       Byte value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_I2C_NACK) on NACK
 *                           D_ERR_HAL(ERR_HAL_I2C_TIMEOUT) on timeout
 */
EStatus HAL_I2CC_WriteReg(const U8 paramu8DevAddr,
                          const U8 paramu8RegAddr,
                          const U8 paramu8Data);

/**
 * @brief  Reads the I2C IP status register.
 *
 * @param  parampu32Status   Pointer to store status register value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Status is NULL
 */
EStatus HAL_I2CC_GetStatus(U32 *parampu32Status);

/**
 * @brief  Resets the I2C IP core to its default state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_I2CC_Reset(void);

#endif /* HAL_I2CC_H */