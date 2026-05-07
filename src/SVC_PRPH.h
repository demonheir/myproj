/**
 ******************************************************************************
 * @file    SVC_PRPH.h
 * @brief   SVC Peripheral Service — Public Interface
 *
 * @details Exposes public API for all peripheral read/write operations.
 *          Orchestrates SPI-A, SPI-B, I2C and PMBus operations by
 *          calling the correct HAL function based on operation parameters.
 *
 *          No AXI register knowledge.
 *          No Ayar Protocol packet knowledge.
 *          No LWIP or FreeRTOS calls.
 *          Pure operation orchestration only.
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h, ERR_HAND.h and HAL headers.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef SVC_PRPH_H
#define SVC_PRPH_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"
#include "HAL_SPIA.h"
#include "HAL_SPIB.h"
#include "HAL_I2CC.h"
#include "HAL_PMBX.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes all peripheral HAL modules.
 *         Calls Init on SPI-A, SPI-B, I2C and PMBus HAL.
 *         Must be called once at system startup.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK if all peripherals initialized
 *                  First encountered error code if any init fails
 */
EStatus SVC_PRPH_Init(void);

/**
 * @brief  Reads a register from the SPI-A peripheral (PMOD1).
 *
 * @param  paramu8RegAddr    Register address to read
 * @param  parampu32Data     Pointer to store read value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_READ_FAIL) on HAL failure
 */
EStatus SVC_PRPH_SPIARead(const U8   paramu8RegAddr,
                                U32 *parampu32Data);

/**
 * @brief  Writes a register to the SPI-A peripheral (PMOD1).
 *
 * @param  paramu8RegAddr    Register address to write
 * @param  paramu32Data      Data value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_WRITE_FAIL) on HAL failure
 */
EStatus SVC_PRPH_SPIAWrite(const U8  paramu8RegAddr,
                           const U32 paramu32Data);

/**
 * @brief  Reads a register from the SPI-B peripheral (PMOD2).
 *
 * @param  paramu8RegAddr    Register address to read
 * @param  parampu32Data     Pointer to store read value
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_READ_FAIL) on HAL failure
 */
EStatus SVC_PRPH_SPIBRead(const U8   paramu8RegAddr,
                               U32 *parampu32Data);

/**
 * @brief  Writes a register to the SPI-B peripheral (PMOD2).
 *
 * @param  paramu8RegAddr    Register address to write
 * @param  paramu32Data      Data value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_WRITE_FAIL) on HAL failure
 */
EStatus SVC_PRPH_SPIBWrite(const U8  paramu8RegAddr,
                           const U32 paramu32Data);

/**
 * @brief  Reads a register from the I2C peripheral (PMOD3).
 *
 * @param  paramu8DevAddr    7-bit I2C device address
 * @param  paramu8RegAddr    Register address to read
 * @param  parampu8Data      Pointer to store read byte
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_READ_FAIL) on HAL failure
 */
EStatus SVC_PRPH_I2CRead(const U8  paramu8DevAddr,
                         const U8  paramu8RegAddr,
                               U8 *parampu8Data);

/**
 * @brief  Writes a register to the I2C peripheral (PMOD3).
 *
 * @param  paramu8DevAddr    7-bit I2C device address
 * @param  paramu8RegAddr    Register address to write
 * @param  paramu8Data       Byte value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_WRITE_FAIL) on HAL failure
 */
EStatus SVC_PRPH_I2CWrite(const U8 paramu8DevAddr,
                          const U8 paramu8RegAddr,
                          const U8 paramu8Data);

/**
 * @brief  Reads a register from the PMBus peripheral (PMOD4).
 *
 * @param  paramu8DevAddr    7-bit PMBus device address
 * @param  paramu8CmdCode    PMBus command code
 * @param  parampu8Data      Pointer to store read byte
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_READ_FAIL) on HAL failure
 */
EStatus SVC_PRPH_PMBusRead(const U8  paramu8DevAddr,
                           const U8  paramu8CmdCode,
                                 U8 *parampu8Data);

/**
 * @brief  Writes a register to the PMBus peripheral (PMOD4).
 *
 * @param  paramu8DevAddr    7-bit PMBus device address
 * @param  paramu8CmdCode    PMBus command code
 * @param  paramu8Data       Byte value to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_DRV(ERR_DRV_WRITE_FAIL) on HAL failure
 */
EStatus SVC_PRPH_PMBusWrite(const U8 paramu8DevAddr,
                            const U8 paramu8CmdCode,
                            const U8 paramu8Data);

/**
 * @brief  Resets all peripheral HAL modules to default state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK if all peripherals reset successfully
 *                  First encountered error code if any reset fails
 */
EStatus SVC_PRPH_Reset(void);

#endif /* SVC_PRPH_H */