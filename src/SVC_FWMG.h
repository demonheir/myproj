/**
 ******************************************************************************
 * @file    SVC_FWMG.h
 * @brief   SVC FW Management Service — Public Interface
 *
 * @details Exposes public API for FW binary staging and programming.
 *          Manages Ping-Pong buffer swap logic for both reception
 *          and DMA programming phases.
 *
 *          Three responsibilities:
 *          1. Stage   — receive FW chunks into Ping-Pong buffer
 *                       and write to eMMC or DDR4 via HAL_STRG
 *          2. Program — read from storage, feed DMA via Ping-Pong
 *                       buffer for single or dual channel programming
 *          3. Status  — report current FW management session state
 *
 * @note    No extern variables.
 *          No AXI access. No packet handling. No LWIP. No FreeRTOS.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h, ERR_HAND.h, HAL_STRG.h, HAL_DMAX.h.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef SVC_FWMG_H
#define SVC_FWMG_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"
#include "HAL_STRG.h"
#include "HAL_DMAX.h"

/*============================================================================
 * PUBLIC TYPES
 *===========================================================================*/

/**
 * @brief  FW Management session state.
 *         Tracks current phase of the FW transfer and programming flow.
 */
typedef enum
{
    E_FWMG_STATE_IDLE       = 0u,   /**< No active FW session            */
    E_FWMG_STATE_RECEIVING  = 1u,   /**< Receiving FW chunks from GUI    */
    E_FWMG_STATE_STAGED     = 2u,   /**< FW fully staged to storage      */
    E_FWMG_STATE_PROGRAMMING= 3u,   /**< DMA programming in progress     */
    E_FWMG_STATE_COMPLETE   = 4u,   /**< Programming complete            */
    E_FWMG_STATE_ERROR      = 5u    /**< Error — session aborted         */
} EFWMGState;

/**
 * @brief  FW Management session control block.
 *         Holds all state for one complete FW transfer + program session.
 */
typedef struct
{
    EFWMGState  eState;             /**< Current session state           */
    U32         u32TotalFWSize;     /**< Total FW binary size in bytes   */
    U32         u32ReceivedBytes;   /**< Bytes received so far           */
    U32         u32ChunksReceived;  /**< Chunks successfully staged      */
    U32         u32TotalChunks;     /**< Total expected chunks           */
    EFlashTarget eFlashTarget;      /**< Programming target              */
    EStorageTarget eStorageTarget;  /**< Active storage target           */
} FWMGSession_t;

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the FW management service.
 *         Sets up Ping-Pong buffer control blocks and
 *         initializes HAL_STRG and HAL_DMAX.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_APP(ERR_APP_FW_STAGE_FAIL) on HAL init failure
 */
EStatus SVC_FWMG_Init(void);

/**
 * @brief  Starts a new FW transfer session.
 *         Resets session state, validates FW size, decides storage target.
 *         Must be called before first SVC_FWMG_StageChunk call.
 *
 * @param  paramu32TotalFWSize   Total FW binary size in bytes
 * @return EStatus               ERR_STATUS_OK on success
 *                               D_ERR_APP(ERR_APP_FW_SIZE) if size invalid
 */
EStatus SVC_FWMG_StartSession(const U32 paramu32TotalFWSize);

/**
 * @brief  Stages one FW chunk to storage via Ping-Pong buffer.
 *         Copies chunk into active Ping-Pong buffer, swaps buffers,
 *         writes filled buffer to HAL_STRG at correct offset.
 *         Called once per received chunk from APL FWReceiver Task.
 *
 * @param  parampu8ChunkData   Pointer to chunk data bytes
 * @param  paramu32ChunkLen    Chunk size in bytes
 * @param  paramu32Offset      Byte offset in FW binary for this chunk
 * @return EStatus             ERR_STATUS_OK on success
 *                             D_ERR_APP(ERR_APP_FW_STAGE_FAIL) on failure
 *                             D_ERR_APP(ERR_INVALID_STATE) if no active session
 */
EStatus SVC_FWMG_StageChunk(const U8  *parampu8ChunkData,
                             const U32  paramu32ChunkLen,
                             const U32  paramu32Offset);

/**
 * @brief  Marks the FW staging as complete.
 *         Validates all expected chunks received, transitions state.
 *         Must be called after last chunk staged successfully.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK if all chunks received
 *                  D_ERR_APP(ERR_APP_FW_STAGE_FAIL) if chunks missing
 */
EStatus SVC_FWMG_StageComplete(void);

/**
 * @brief  Programs staged FW to target PMOD via DMA.
 *         Reads from storage through Ping-Pong DMA buffers.
 *         Supports single (PMOD1 or PMOD2) programming.
 *         Blocks until all DMA transfers complete.
 *
 * @param  parameTarget    Flash target — E_FLASH_PMOD1 or E_FLASH_PMOD2
 * @return EStatus         ERR_STATUS_OK on success
 *                         D_ERR_APP(ERR_APP_FW_PROG_FAIL) on DMA failure
 *                         D_ERR_APP(ERR_INVALID_STATE) if not staged
 */
EStatus SVC_FWMG_Program(const EFlashTarget parameTarget);

/**
 * @brief  Programs staged FW to BOTH PMOD1 and PMOD2 simultaneously.
 *         Reads from storage through Ping-Pong DMA buffers.
 *         Both DMA channels read same buffer — identical FW guaranteed.
 *         Buffer swap only after BOTH DMA channels complete.
 *         Blocks until all dual DMA transfers complete.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_APP(ERR_APP_FW_PROG_FAIL) on DMA failure
 *                  D_ERR_APP(ERR_INVALID_STATE) if not staged
 */
EStatus SVC_FWMG_ProgramDual(void);

/**
 * @brief  Returns current FW management session state.
 *
 * @param  parampstSession   Pointer to FWMGSession_t to populate
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if pointer NULL
 */
EStatus SVC_FWMG_GetSession(FWMGSession_t *parampstSession);

/**
 * @brief  Aborts the current FW session and resets to idle state.
 *         Resets DMA channels, clears Ping-Pong buffers, resets state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK always
 */
EStatus SVC_FWMG_Abort(void);

#endif /* SVC_FWMG_H */