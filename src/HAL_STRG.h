/**
 ******************************************************************************
 * @file    HAL_STRG.h
 * @brief   HAL Storage — Public Interface (eMMC + DDR4)
 *
 * @details Exposes public API for FW binary staging to eMMC and DDR4.
 *          KR260 decides storage target based on FW size threshold.
 *          FW size below D_STORAGE_DDR4_THRESHOLD → DDR4
 *          FW size above D_STORAGE_DDR4_THRESHOLD → eMMC
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef HAL_STRG_H
#define HAL_STRG_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the storage subsystem.
 *         Prepares both eMMC and DDR4 interfaces.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_EMMC_ERROR) on eMMC init failure
 */
EStatus HAL_STRG_Init(void);

/**
 * @brief  Decides storage target and writes FW chunk to selected target.
 *         Decision rule: FW size <= D_STORAGE_DDR4_THRESHOLD → DDR4
 *                        FW size >  D_STORAGE_DDR4_THRESHOLD → eMMC
 *
 * @param  paramu32TotalFWSize   Total FW binary size in bytes (for decision)
 * @param  paramu32Offset        Byte offset within staging area to write
 * @param  parampu8Data          Pointer to data buffer to write
 * @param  paramu32Len           Number of bytes to write
 * @return EStatus               ERR_STATUS_OK on success
 *                               D_ERR_HAL(ERR_NULL_PTR) if data pointer NULL
 *                               D_ERR_HAL(ERR_OUT_OF_BOUNDS) if offset invalid
 */
EStatus HAL_STRG_Write(const U32  paramu32TotalFWSize,
                       const U32  paramu32Offset,
                             U8  *parampu8Data,
                       const U32  paramu32Len);

/**
 * @brief  Reads data from the staging area.
 *         Reads from whichever target was selected during last Write.
 *
 * @param  paramu32Offset    Byte offset within staging area to read
 * @param  parampu8Data      Pointer to buffer to store read data
 * @param  paramu32Len       Number of bytes to read
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if data pointer NULL
 *                           D_ERR_HAL(ERR_OUT_OF_BOUNDS) if offset invalid
 */
EStatus HAL_STRG_Read(const U32  paramu32Offset,
                            U8  *parampu8Data,
                      const U32  paramu32Len);

/**
 * @brief  Returns which storage target is currently active.
 *
 * @param  parampeTarget    Pointer to store active EStorageTarget
 * @return EStatus          ERR_STATUS_OK on success
 *                          D_ERR_HAL(ERR_NULL_PTR) if parampeTarget NULL
 *                          D_ERR_HAL(ERR_NOT_INITIALIZED) if not initialized
 */
EStatus HAL_STRG_GetTarget(EStorageTarget *parampeTarget);

/**
 * @brief  Writes data directly to eMMC at specified offset.
 *         Used by ERR_HAND for error log NVM writes.
 *
 * @param  paramu32Offset    Byte offset in eMMC to write
 * @param  parampu8Data      Pointer to data buffer
 * @param  paramu32Len       Number of bytes to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_EMMC_ERROR) on failure
 */
EStatus HAL_STRG_EMMCWrite(const U32  paramu32Offset,
                                 U8  *parampu8Data,
                           const U32  paramu32Len);

/**
 * @brief  Writes data directly to DDR4 at specified address offset.
 *
 * @param  paramu32Offset    Byte offset from DDR4_FW_STAGE_BASE_ADDR
 * @param  parampu8Data      Pointer to data buffer
 * @param  paramu32Len       Number of bytes to write
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_HAL_DDR_ERROR) on failure
 */
EStatus HAL_STRG_DDR4Write(const U32  paramu32Offset,
                                 U8  *parampu8Data,
                           const U32  paramu32Len);

#endif /* HAL_STRG_H */