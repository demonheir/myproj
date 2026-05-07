/**
 ******************************************************************************
 * @file    DAL_DATA.h
 * @brief   DAL Data Handler — Public Interface
 *
 * @details Exposes public API for extracting payload data from parsed
 *          AyarPacket_t and constructing response payloads.
 *
 *          Responsibilities:
 *          1. Extract — pull register address, device address, data
 *                       out of AyarPacket_t payload for SVC consumption
 *          2. Build Response — construct register read response payload
 *                              for APL to send back to GUI
 *          3. Identify — determine which peripheral the packet targets
 *                        based on Interface Code
 *
 * @note    No extern variables.
 *          No HW access. No FreeRTOS calls. No LWIP calls.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef DAL_DATA_H
#define DAL_DATA_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC TYPES
 *===========================================================================*/

/**
 * @brief  Peripheral interface identifier decoded from Interface Code.
 *         Used by APL Command Handler to route to correct SVC function.
 */
typedef enum
{
    E_IFACE_SPIA    = 0u,   /**< SPI-A  — PMOD1 — Interface Code "SPA" */
    E_IFACE_SPIB    = 1u,   /**< SPI-B  — PMOD2 — Interface Code "SPB" */
    E_IFACE_I2CC    = 2u,   /**< I2C    — PMOD3 — Interface Code "I2C" */
    E_IFACE_PMBX    = 3u,   /**< PMBus  — PMOD4 — Interface Code "PMB" */
    E_IFACE_FWRX    = 4u,   /**< FW Receive     — Interface Code "FWR" */
    E_IFACE_FWPG    = 5u,   /**< FW Program     — Interface Code "FWP" */
    E_IFACE_SYSC    = 6u,   /**< System Command — Interface Code "SYS" */
    E_IFACE_UNKNOWN = 7u    /**< Unknown interface code                 */
} EIfaceID;

/**
 * @brief  Extracted register operation parameters.
 *         Populated by DAL_DATA_ExtractRegOp for SPI/I2C/PMBus operations.
 */
typedef struct
{
    U8  u8DevAddr;      /**< Device address (I2C/PMBus only — 0 for SPI) */
    U8  u8RegAddr;      /**< Register or command code address             */
    U32 u32Data;        /**< Write data (valid for write ops only)        */
    U8  u8IsWrite;      /**< D_TRUE = write operation, D_FALSE = read     */
} RegOpParams_t;

/**
 * @brief  Extracted FW chunk parameters.
 *         Populated by DAL_DATA_ExtractFWChunk for firmware reception.
 */
typedef struct
{
    U8  *pu8ChunkData;      /**< Pointer to chunk data in packet payload  */
    U32  u32ChunkLen;       /**< Chunk data length in bytes               */
    U32  u32TotalFWSize;    /**< Total FW binary size (from first chunk)  */
    U32  u32ChunkOffset;    /**< Byte offset of this chunk in FW binary   */
} FWChunkParams_t;

/**
 * @brief  Extracted FW program parameters.
 *         Populated by DAL_DATA_ExtractFWProg for programming command.
 */
typedef struct
{
    EFlashTarget eFlashTarget;  /**< PMOD1 / PMOD2 / BOTH */
} FWProgParams_t;

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the DAL data handler module.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 */
EStatus DAL_DATA_Init(void);

/**
 * @brief  Identifies the target peripheral from packet Interface Code.
 *         Maps 3-byte ASCII Interface Code to EIfaceID enum.
 *
 * @param  parampstPacket    Pointer to parsed AyarPacket_t
 * @param  parampeIfaceID    Pointer to store resolved EIfaceID
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_APP(ERR_APP_INVALID_IFACE) if unknown code
 */
EStatus DAL_DATA_GetIfaceID(const AyarPacket_t *parampstPacket,
                                  EIfaceID     *parampeIfaceID);

/**
 * @brief  Extracts register operation parameters from packet payload.
 *         Used for SPI-A, SPI-B, I2C, PMBus read/write commands.
 *
 *         Payload format for register operations:
 *         [DevAddr(1B)][RegAddr(1B)][Data(4B)] — Write
 *         [DevAddr(1B)][RegAddr(1B)]            — Read
 *
 * @param  parampstPacket    Pointer to parsed AyarPacket_t
 * @param  parampstRegOp     Pointer to RegOpParams_t to populate
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_APP(ERR_APP_PKT_LENGTH) if payload too short
 */
EStatus DAL_DATA_ExtractRegOp(const AyarPacket_t *parampstPacket,
                                    RegOpParams_t *parampstRegOp);

/**
 * @brief  Extracts FW chunk parameters from packet payload.
 *         Used by FWReceiver Task for firmware reception.
 *
 *         Payload format for FW chunks:
 *         [TotalFWSize(4B)][ChunkOffset(4B)][ChunkData(N bytes)]
 *
 * @param  parampstPacket    Pointer to parsed AyarPacket_t
 * @param  parampstFWChunk   Pointer to FWChunkParams_t to populate
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_APP(ERR_APP_FW_SIZE) if FW size invalid
 *                           D_ERR_APP(ERR_APP_PKT_LENGTH) if payload short
 */
EStatus DAL_DATA_ExtractFWChunk(const AyarPacket_t *parampstPacket,
                                      FWChunkParams_t *parampstFWChunk);

/**
 * @brief  Extracts FW programming parameters from packet payload.
 *         Used by ProgramManager Task for flash programming command.
 *
 *         Payload format for FW program command:
 *         [FlashTarget(1B)] — 0=PMOD1, 1=PMOD2, 2=BOTH
 *
 * @param  parampstPacket    Pointer to parsed AyarPacket_t
 * @param  parampstFWProg    Pointer to FWProgParams_t to populate
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_APP(ERR_APP_PKT_LENGTH) if payload short
 */
EStatus DAL_DATA_ExtractFWProg(const AyarPacket_t *parampstPacket,
                                     FWProgParams_t *parampstFWProg);

/**
 * @brief  Builds a register read response payload into AyarPacket_t.
 *         Called after SVC returns read data — before DAL_PACK_Build.
 *
 *         Response payload format:
 *         [RegAddr(1B)][ReadData(4B)]
 *
 * @param  paramu8RegAddr    Register address that was read
 * @param  paramu32ReadData  Data value read from register
 * @param  parampstPacket    Pointer to AyarPacket_t to populate data field
 * @param  parampu8DataBuf   Buffer to hold response payload bytes
 * @param  paramu32BufSize   Size of parampu8DataBuf in bytes (min 5)
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_OUT_OF_BOUNDS if buffer too small
 */
EStatus DAL_DATA_BuildRegResponse(const U8           paramu8RegAddr,
                                  const U32          paramu32ReadData,
                                        AyarPacket_t *parampstPacket,
                                        U8           *parampu8DataBuf,
                                  const U32          paramu32BufSize);

#endif /* DAL_DATA_H */