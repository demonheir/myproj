/**
 ******************************************************************************
 * @file    ERR_HAND.h
 * @brief   Error Handler — Public Interface
 *
 * @details Exposes public API for error logging, reporting and decoding.
 *          Used by all layers — APL, SVC, DAL, HAL.
 *
 *          Three responsibilities:
 *          1. ERR_HAND_Log    — Store error to non-volatile memory (eMMC)
 *          2. ERR_HAND_Report — Send error to Python GUI via LWIP TCP
 *          3. ERR_HAND_Decode — Decompose EStatus into ErrorField_t
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Single exit point per function (Coding Standard 10.2).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef ERR_HAND_H
#define ERR_HAND_H

#include "ERR_DEFS.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the error handler module.
 *         Must be called once at system startup before any other
 *         ERR_HAND function is used.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_MISC(ERR_MISC_UNKNOWN) on failure
 */
EStatus ERR_HAND_Init(void);

/**
 * @brief  Logs an error code to non-volatile memory (eMMC).
 *         Stores the full 32-bit EStatus, source file name,
 *         line number, and timestamp for post-mortem analysis.
 *
 * @param  paramStatus    Full 32-bit EStatus error code to log
 * @param  parampu8File   Source file name string (from __FILE__)
 * @param  paramu32Line   Source line number (from __LINE__)
 * @return EStatus        ERR_STATUS_OK on success
 *                        D_ERR_MISC(ERR_MISC_NVM_LOG_FAIL) on failure
 */
EStatus ERR_HAND_Log(const EStatus   paramStatus,
                     const U8       *parampu8File,
                     const U32       paramu32Line);

/**
 * @brief  Reports an error to the Python GUI over TCP/IP via LWIP.
 *         Builds an Ayar Protocol error response packet and sends
 *         it immediately to the connected host.
 *         Called when a user-requested operation encounters an error.
 *
 * @param  paramStatus    Full 32-bit EStatus error code to report
 * @param  paramu8SeqNum  Sequence number of the failed command packet
 * @return EStatus        ERR_STATUS_OK on success
 *                        D_ERR_MISC(ERR_MISC_REPORT_FAIL) on failure
 */
EStatus ERR_HAND_Report(const EStatus   paramStatus,
                        const U8        paramu8SeqNum);

/**
 * @brief  Decodes a full 32-bit EStatus into individual layer fields.
 *         Populates an ErrorField_t structure for diagnostic use.
 *
 * @param  paramStatus     Full 32-bit EStatus error code to decode
 * @param  parampstField   Pointer to ErrorField_t to populate
 * @return EStatus         ERR_STATUS_OK on success
 *                         D_ERR_HAL(EPRJ_NULL_PTR) if parampstField is NULL
 */
EStatus ERR_HAND_Decode(const EStatus   paramStatus,
                        ErrorField_t   *parampstField);

/*============================================================================
 * CONVENIENCE MACROS — LOGGING WITH FILE AND LINE
 * Wraps ERR_HAND_Log with automatic __FILE__ and __LINE__ injection.
 * Use these macros instead of calling ERR_HAND_Log directly.
 *===========================================================================*/

/**
 * @brief  Logs an error with automatic file and line capture.
 *         Use this macro at every error detection point.
 *
 * @param  STATUS   EStatus value to log
 *
 * @example
 *   eStatus = HAL_SPIA_ReadReg(u8Addr, &u32Data);
 *   if (D_IS_ERR(eStatus))
 *   {
 *       D_ERR_LOG(eStatus);
 *   }
 */
#define D_ERR_LOG(STATUS) \
    ERR_HAND_Log((STATUS), (const U8 *)__FILE__, (U32)__LINE__)

/**
 * @brief  Logs and reports an error to GUI in one call.
 *         Use at APL layer when a user command fails.
 *
 * @param  STATUS   EStatus value to log and report
 * @param  SEQNUM   Sequence number of the failed packet
 */
#define D_ERR_LOG_REPORT(STATUS, SEQNUM)        \
    do                                          \
    {                                           \
        D_ERR_LOG(STATUS);                      \
        ERR_HAND_Report((STATUS), (SEQNUM));    \
    } while (0)

#endif /* ERR_HAND_H */