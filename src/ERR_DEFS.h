/**
 ******************************************************************************
 * @file    ERR_DEFS.h
 * @brief   Centralized Error Code Definitions — Project Wide
 *
 * @details Defines all error codes used across every layer.
 *          Organized as per the 32-bit error field architecture:
 *
 *          Bit Layout of EStatus (32-bit):
 *          [31:24] Miscellaneous
 *          [23:16] Application
 *          [15: 8] IC Driver
 *          [ 7: 0] Peripheral HAL
 *
 *          Error propagation rule:
 *          HAL     → return D_ERR_HAL(code)
 *          Driver  → return D_ERR_DRV(code)
 *          App     → return D_ERR_APP(code)
 *          Misc    → return D_ERR_MISC(code)
 *
 * @note    NO function prototypes.
 *          NO extern variables.
 *          NO logic.
 *          All error codes are U8 range (0x00 - 0xFF) per layer.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef ERR_DEFS_H
#define ERR_DEFS_H

#include "CPM_CONF.h"

/*============================================================================
 * GENERIC ERROR CODES — COMMON ACROSS ALL LAYERS
 * As per Error Handling Spec — applicable at any layer
 * Use with appropriate D_ERR_HAL / D_ERR_DRV / D_ERR_APP macro
 *===========================================================================*/

typedef enum
{
    EPRJ_OK                  = 0x00u,    /**< No error — success                  */
    EPRJ_NULL_ARGS           = 0x01u,    /**< NULL argument passed to function     */
    EPRJ_NULL_PARAM          = 0x02u,    /**< NULL parameter detected              */
    EPRJ_NULL_PTR            = 0x03u,    /**< NULL pointer dereference detected    */
    EPRJ_NULL_FUNC           = 0x04u,    /**< NULL function pointer detected       */
    EPRJ_FUNC_ERROR          = 0x05u,    /**< General function execution error     */
    EPRJ_OUT_OF_BOUNDS       = 0x06u,    /**< Index or value out of valid range    */
    EPRJ_INVALID_STATE       = 0x07u,    /**< Operation invalid in current state   */
    EPRJ_TIMEOUT             = 0x08u,    /**< Operation timed out                  */
    EPRJ_NOT_INITIALIZED     = 0x09u,    /**< Module or peripheral not initialized */
    EPRJ_ALREADY_INITIALIZED = 0x0Au,    /**< Module already initialized           */
    EPRJ_INVALID_LENGTH      = 0x0Bu,    /**< Invalid data length                  */
    EPRJ_BUFFER_FULL         = 0x0Cu,    /**< Buffer capacity exceeded             */
    EPRJ_BUFFER_EMPTY        = 0x0Du,    /**< Buffer has no data                   */
    EPRJ_BUFFER_OVERLAP      = 0x0Eu,    /**< Buffer address overlap detected      */
    EPRJ_NOT_SUPPORTED       = 0x0Fu     /**< Operation not supported              */
} EGenericError;

/*============================================================================
 * HAL LAYER ERROR CODES
 * Used with D_ERR_HAL(code) — maps to bits 7:0 of EStatus
 * Covers AXI register access, DMA, eMMC, DDR4 operations
 *===========================================================================*/

typedef enum
{
    ERR_HAL_OK              = 0x00u,    /**< HAL operation success               */
    ERR_HAL_AXI_TIMEOUT     = 0x01u,    /**< AXI bus transfer timed out          */
    ERR_HAL_AXI_ERROR       = 0x02u,    /**< AXI bus error response              */
    ERR_HAL_SPI_TIMEOUT     = 0x03u,    /**< SPI transfer timed out              */
    ERR_HAL_SPI_ERROR       = 0x04u,    /**< SPI transfer error                  */
    ERR_HAL_I2C_TIMEOUT     = 0x05u,    /**< I2C transfer timed out              */
    ERR_HAL_I2C_ERROR       = 0x06u,    /**< I2C transfer error                  */
    ERR_HAL_I2C_NACK        = 0x07u,    /**< I2C NACK received from device       */
    ERR_HAL_PMBUS_TIMEOUT   = 0x08u,    /**< PMBus transfer timed out            */
    ERR_HAL_PMBUS_ERROR     = 0x09u,    /**< PMBus transfer error                */
    ERR_HAL_PMBUS_NACK      = 0x0Au,    /**< PMBus NACK received from device     */
    ERR_HAL_DMA_TIMEOUT     = 0x0Bu,    /**< DMA transfer timed out              */
    ERR_HAL_DMA_ERROR       = 0x0Cu,    /**< DMA transfer error                  */
    ERR_HAL_DMA_BUSY        = 0x0Du,    /**< DMA channel already in use          */
    ERR_HAL_EMMC_TIMEOUT    = 0x0Eu,    /**< eMMC write/read timed out           */
    ERR_HAL_EMMC_ERROR      = 0x0Fu,    /**< eMMC write/read error               */
    ERR_HAL_DDR_ERROR       = 0x10u,    /**< DDR4 write/read error               */
    ERR_HAL_INVALID_ADDR    = 0x11u,    /**< Invalid peripheral base address     */
    ERR_HAL_INVALID_REG     = 0x12u     /**< Invalid register address            */
} EHalError;

/*============================================================================
 * IC DRIVER LAYER ERROR CODES
 * Used with D_ERR_DRV(code) — maps to bits 15:8 of EStatus
 * Covers SPI Flash, ADP5589 I2C, TPS546E25 PMBus device errors
 *===========================================================================*/

typedef enum
{
    ERR_DRV_OK              = 0x00u,    /**< Driver operation success            */
    ERR_DRV_INIT_FAIL       = 0x01u,    /**< Device initialization failed        */
    ERR_DRV_READ_FAIL       = 0x02u,    /**< Device register read failed         */
    ERR_DRV_WRITE_FAIL      = 0x03u,    /**< Device register write failed        */
    ERR_DRV_INVALID_REG     = 0x04u,    /**< Invalid register address for device */
    ERR_DRV_INVALID_DATA    = 0x05u,    /**< Invalid data value for register     */
    ERR_DRV_DEVICE_BUSY     = 0x06u,    /**< Device busy — operation not allowed */
    ERR_DRV_DEVICE_FAULT    = 0x07u,    /**< Device reported fault condition     */
    ERR_DRV_FLASH_ERASE     = 0x08u,    /**< Flash erase operation failed        */
    ERR_DRV_FLASH_PROGRAM   = 0x09u,    /**< Flash program operation failed      */
    ERR_DRV_FLASH_VERIFY    = 0x0Au,    /**< Flash verify after program failed   */
    ERR_DRV_FLASH_PROTECTED = 0x0Bu,    /**< Flash sector write protected        */
    ERR_DRV_PMBUS_CRC       = 0x0Cu,    /**< PMBus CRC check failed              */
    ERR_DRV_PMBUS_FAULT     = 0x0Du,    /**< PMBus device fault status set       */
    ERR_DRV_I2C_ADDR        = 0x0Eu     /**< I2C device address not found        */
} EDriverError;

/*============================================================================
 * APPLICATION LAYER ERROR CODES
 * Used with D_ERR_APP(code) — maps to bits 23:16 of EStatus
 * Covers FW programming, command handling, task level errors
 *===========================================================================*/

typedef enum
{
    ERR_APP_OK              = 0x00u,    /**< Application operation success       */
    ERR_APP_INVALID_CMD     = 0x01u,    /**< Unknown or invalid command received */
    ERR_APP_INVALID_IFACE   = 0x02u,    /**< Invalid interface code in packet    */
    ERR_APP_PKT_START_BYTE  = 0x03u,    /**< Packet start byte mismatch          */
    ERR_APP_PKT_STOP_BYTE   = 0x04u,    /**< Packet stop byte mismatch           */
    ERR_APP_PKT_CHECKSUM    = 0x05u,    /**< Packet checksum validation failed   */
    ERR_APP_PKT_LENGTH      = 0x06u,    /**< Packet length out of valid range    */
    ERR_APP_SEQ_MISMATCH    = 0x07u,    /**< Sequence number mismatch            */
    ERR_APP_FW_SIZE         = 0x08u,    /**< FW binary size out of valid range   */
    ERR_APP_FW_STAGE_FAIL   = 0x09u,    /**< FW staging to storage failed        */
    ERR_APP_FW_PROG_FAIL    = 0x0Au,    /**< FW programming via DMA failed       */
    ERR_APP_FW_VERIFY_FAIL  = 0x0Bu,    /**< FW verification after program fail  */
    ERR_APP_MAX_RETRY       = 0x0Cu,    /**< Maximum chunk retry count exceeded  */
    ERR_APP_TCP_SEND        = 0x0Du,    /**< TCP send to GUI failed              */
    ERR_APP_TCP_RECV        = 0x0Eu,    /**< TCP receive from GUI failed         */
    ERR_APP_STORAGE_FULL    = 0x0Fu,    /**< Storage target has no space         */
    ERR_APP_TASK_NOTIFY     = 0x10u     /**< FreeRTOS task notification failed   */
} EAppError;

/*============================================================================
 * MISCELLANEOUS ERROR CODES
 * Used with D_ERR_MISC(code) — maps to bits 31:24 of EStatus
 * Covers errors not belonging to any specific layer
 *===========================================================================*/

typedef enum
{
    ERR_MISC_OK             = 0x00u,    /**< No miscellaneous error              */
    ERR_MISC_UNKNOWN        = 0x01u,    /**< Unknown error — unclassified        */
    ERR_MISC_ASSERT         = 0x02u,    /**< Assertion failure detected          */
    ERR_MISC_STACK_OVF      = 0x03u,    /**< FreeRTOS stack overflow detected    */
    ERR_MISC_HEAP_FAIL      = 0x04u,    /**< FreeRTOS heap allocation failed     */
    ERR_MISC_NVM_LOG_FAIL   = 0x05u,    /**< Error logging to NVM failed         */
    ERR_MISC_REPORT_FAIL    = 0x06u     /**< Error reporting to host failed      */
} EMiscError;

/*============================================================================
 * COMPOSITE ERROR CODE HELPERS
 * Pre-built common EStatus values combining layer + code
 * Ready to use — no macro call needed at point of return
 *===========================================================================*/

/** @brief Success — zero across all 32 bits */
#define ERR_STATUS_OK                   (0x00000000u)

/** @brief HAL NULL pointer error — ready to return from HAL function */
#define ERR_STATUS_HAL_NULL_PTR         (D_ERR_HAL(EPRJ_NULL_PTR))

/** @brief HAL AXI timeout error — ready to return from HAL function */
#define ERR_STATUS_HAL_AXI_TIMEOUT      (D_ERR_HAL(ERR_HAL_AXI_TIMEOUT))

/** @brief HAL DMA timeout error — ready to return from HAL function */
#define ERR_STATUS_HAL_DMA_TIMEOUT      (D_ERR_HAL(ERR_HAL_DMA_TIMEOUT))

/** @brief APP checksum error — ready to return from DAL/APL function */
#define ERR_STATUS_APP_CHECKSUM         (D_ERR_APP(ERR_APP_PKT_CHECKSUM))

/** @brief APP invalid command error */
#define ERR_STATUS_APP_INVALID_CMD      (D_ERR_APP(ERR_APP_INVALID_CMD))

/** @brief APP max retry exceeded error */
#define ERR_STATUS_APP_MAX_RETRY        (D_ERR_APP(ERR_APP_MAX_RETRY))

#endif /* ERR_DEFS_H */