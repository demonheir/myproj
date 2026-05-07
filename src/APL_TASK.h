/**
 ******************************************************************************
 * @file    APL_TASK.h
 * @brief   APL FreeRTOS Tasks — Public Interface
 *
 * @details Exposes task creation function and result type used
 *          for inter-task communication back to CmdHandler.
 *
 *          4 Tasks:
 *          1. CmdHandler  — Owns TCP. Routes all commands.
 *          2. StrgWriter  — Owns storage writes via SVC_FWMG.
 *          3. ProgManager — Owns DMA programming via SVC_FWMG.
 *          4. StatMonitor — Owns status collection and heartbeat.
 *
 * @note    No extern variables.
 *          Depends on CPM, ERR, DAL, SVC, APL_COMM headers.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef APL_TASK_H
#define APL_TASK_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"
#include "DAL_PACK.h"
#include "DAL_DATA.h"
#include "SVC_PRPH.h"
#include "SVC_FWMG.h"
#include "APL_COMM.h"

/* FreeRTOS includes */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/*============================================================================
 * PUBLIC TYPES
 *===========================================================================*/

/**
 * @brief  Result type identifier — tells CmdHandler what result arrived.
 */
typedef enum
{
    E_RESULT_STRG_WRITE_OK      = 0u,  /**< StrgWriter chunk write OK      */
    E_RESULT_STRG_WRITE_FAIL    = 1u,  /**< StrgWriter chunk write failed  */
    E_RESULT_STRG_XFER_DONE     = 2u,  /**< StrgWriter all chunks written  */
    E_RESULT_PROG_DONE          = 3u,  /**< ProgManager programming done   */
    E_RESULT_PROG_FAIL          = 4u,  /**< ProgManager programming failed */
    E_RESULT_PROG_PROGRESS      = 5u,  /**< ProgManager progress update    */
    E_RESULT_STATUS_RSP         = 6u,  /**< StatMonitor status response    */
    E_RESULT_HEARTBEAT          = 7u   /**< StatMonitor heartbeat          */
} EResultType;

/**
 * @brief  Result message sent from tasks back to CmdHandler via Queue.
 */
typedef struct
{
    EResultType  eType;         /**< Type of result                        */
    EStatus      eStatus;       /**< EStatus — OK or error code            */
    U8           u8SeqNum;      /**< SeqNum to echo in response packet     */
    U8           u8Percent;     /**< Progress percent (ProgManager only)   */
    SystemStatus_t stSysStatus; /**< Full status (StatMonitor only)        */
} TaskResult_t;

/**
 * @brief  FW chunk write request sent from CmdHandler to StrgWriter.
 */
typedef struct
{
    U8   *pu8ChunkData;         /**< Pointer to chunk data in RX buffer    */
    U32   u32ChunkLen;          /**< Chunk length in bytes                 */
    U32   u32ChunkOffset;       /**< Byte offset in FW binary              */
    U32   u32TotalFWSize;       /**< Total FW binary size                  */
    U8    u8SeqNum;             /**< SeqNum of this chunk — echoed in ACK  */
    BOOL  bIsLastChunk;         /**< D_TRUE if this is the final chunk     */
} FWWriteReq_t;

/**
 * @brief  Programming request context — shared CmdHandler → ProgManager.
 */
typedef struct
{
    EFlashTarget  eFlashTarget;     /**< PMOD1 / PMOD2 / BOTH              */
    U32           u32TotalFWSize;   /**< Total FW size for progress calc   */
    U8            u8SeqNum;         /**< SeqNum of PROG_START command      */
} ProgContext_t;

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Creates all 4 FreeRTOS tasks and inter-task primitives.
 *         Called once from APL_CTRL_Init() before scheduler starts.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK if all tasks created successfully
 *                  D_ERR_APP(ERR_MISC_HEAP_FAIL) if any creation fails
 */
EStatus APL_TASK_CreateAll(void);

/**
 * @brief  CmdHandler Task function.
 *         Owns TCP receive/send. Routes all commands.
 *         Handles peripheral R/W directly via SVC_PRPH.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_TASK_CmdHandler(void *pvArgs);

/**
 * @brief  StrgWriter Task function.
 *         Writes FW chunks to eMMC/DDR4 via SVC_FWMG_StageChunk.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_TASK_StrgWriter(void *pvArgs);

/**
 * @brief  ProgManager Task function.
 *         Executes DMA programming via SVC_FWMG_Program/ProgramDual.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_TASK_ProgManager(void *pvArgs);

/**
 * @brief  StatMonitor Task function.
 *         Collects system status and sends heartbeat every 2 seconds.
 *
 * @param  pvArgs  FreeRTOS task parameter (unused)
 */
void APL_TASK_StatMonitor(void *pvArgs);

#endif /* APL_TASK_H */
