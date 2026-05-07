/**
 ******************************************************************************
 * @file    APL_TASK.c
 * @brief   APL FreeRTOS Tasks — Implementation
 *
 * @details Implements all 4 FreeRTOS tasks and inter-task primitives.
 *
 *          Flow Control (Option B):
 *          CmdHandler queues chunk to StrgWriter then BLOCKS on
 *          result queue. ACK/NACK sent ONLY after StrgWriter confirms
 *          write result. Guarantees GUI never receives ACK for failed write.
 *          gxMutex_PingPong retained for abort handling only.
 *
 * @note    No extern variables. All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *          No dynamic memory — all buffers statically allocated.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "APL_TASK.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Queue depth for FW chunk write requests */
#define APL_TASK_FW_QUEUE_DEPTH         (2u)

/** @brief Queue depth for task results back to CmdHandler */
#define APL_TASK_RESULT_QUEUE_DEPTH     (8u)

/** @brief StatMonitor heartbeat period in milliseconds */
#define APL_TASK_HEARTBEAT_MS           (2000u)

/** @brief Max retry count for chunk retransmission */
#define APL_TASK_MAX_CHUNK_RETRY        (D_MAX_CHUNK_RETRY)

/** @brief TCP receive buffer size */
#define APL_TASK_TCP_RX_BUF_SIZE        (LWIP_TCP_RX_BUF_SIZE)

/** @brief TCP transmit buffer size */
#define APL_TASK_TCP_TX_BUF_SIZE        (LWIP_TCP_TX_BUF_SIZE)

/*============================================================================
 * PRIVATE STATIC BUFFERS
 *===========================================================================*/

/** @brief CmdHandler TCP receive buffer */
static U8 gau8CmdRxBuf[APL_TASK_TCP_RX_BUF_SIZE];

/** @brief CmdHandler TCP transmit buffer */
static U8 gau8CmdTxBuf[APL_TASK_TCP_TX_BUF_SIZE];

/*============================================================================
 * PRIVATE MODULE STATE — INTER-TASK PRIMITIVES
 *===========================================================================*/

/** @brief Queue — CmdHandler sends FW chunk write requests to StrgWriter */
static QueueHandle_t     gxQueue_FWChunk     = D_NULL;

/** @brief Queue — All tasks send results back to CmdHandler */
static QueueHandle_t     gxQueue_CmdResult   = D_NULL;

/** @brief Semaphore — CmdHandler signals ProgManager to start */
static SemaphoreHandle_t gxSem_ProgStart     = D_NULL;

/** @brief Semaphore — CmdHandler signals abort to active task */
static SemaphoreHandle_t gxSem_Abort         = D_NULL;

/**
 * @brief  Mutex — Ping-Pong buffer flow control.
 *         Taken by StrgWriter when writing.
 *         CmdHandler takes before ACK — ensures buffer free.
 */
static SemaphoreHandle_t gxMutex_PingPong    = D_NULL;

/** @brief StatMonitor task handle — for direct task notification */
static TaskHandle_t      gxTask_StatMonitor  = D_NULL;

/** @brief Shared programming context — CmdHandler writes, ProgManager reads */
static ProgContext_t     gstProgContext;

/** @brief Module initialization flag */
static BOOL              gTASK_bInitialized  = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus APL_TASK_HandleRegOp(const AyarPacket_t *parampstPacket,
                                    const EIfaceID      parameIfaceID);
static EStatus APL_TASK_HandleFWChunk(const AyarPacket_t *parampstPacket);
static EStatus APL_TASK_HandleFWProg(const AyarPacket_t *parampstPacket);
static EStatus APL_TASK_HandleStatusReq(const AyarPacket_t *parampstPacket);
static EStatus APL_TASK_HandleAbort(void);
static EStatus APL_TASK_SendResponse(const U8  *parampu8Buf,
                                     const U32  paramu32Len);
static EStatus APL_TASK_ProcessCmdResult(const TaskResult_t *parampstResult);
static void    APL_TASK_BuildSysStatus(SystemStatus_t *parampstStatus);
static U8      APL_TASK_CalcProgPercent(const U32 paramu32BytesDone,
                                        const U32 paramu32Total);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Creates all 4 FreeRTOS tasks and inter-task primitives.
 */
EStatus APL_TASK_CreateAll(void)
{
    EStatus      eStatus  = ERR_STATUS_OK;
    BaseType_t   xResult  = pdFAIL;

    if (gTASK_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_ALREADY_INITIALIZED);
    }
    else
    {
        /* Create inter-task primitives */
        gxQueue_FWChunk   = xQueueCreate(APL_TASK_FW_QUEUE_DEPTH,
                                          sizeof(FWWriteReq_t));
        gxQueue_CmdResult = xQueueCreate(APL_TASK_RESULT_QUEUE_DEPTH,
                                          sizeof(TaskResult_t));
        gxSem_ProgStart   = xSemaphoreCreateBinary();
        gxSem_Abort       = xSemaphoreCreateBinary();
        gxMutex_PingPong  = xSemaphoreCreateMutex();

        /* Validate all primitives created */
        if ((gxQueue_FWChunk   == D_NULL) ||
            (gxQueue_CmdResult == D_NULL) ||
            (gxSem_ProgStart   == D_NULL) ||
            (gxSem_Abort       == D_NULL) ||
            (gxMutex_PingPong  == D_NULL))
        {
            eStatus = D_ERR_APP(ERR_MISC_HEAP_FAIL);
        }
        else
        {
            /* Create Task 1 — CmdHandler (highest priority) */
            xResult = xTaskCreate(APL_TASK_CmdHandler,
                                  "CmdHandler",
                                  TASK_CMD_HANDLER_STACK_SIZE,
                                  D_NULL,
                                  TASK_CMD_HANDLER_PRIORITY,
                                  D_NULL);

            if (xResult != pdPASS)
            {
                eStatus = D_ERR_APP(ERR_MISC_HEAP_FAIL);
            }
        }

        if (D_IS_OK(eStatus))
        {
            /* Create Task 2 — StrgWriter */
            xResult = xTaskCreate(APL_TASK_StrgWriter,
                                  "StrgWriter",
                                  TASK_STORAGE_WRITER_STACK_SIZE,
                                  D_NULL,
                                  TASK_STORAGE_WRITER_PRIORITY,
                                  D_NULL);

            if (xResult != pdPASS)
            {
                eStatus = D_ERR_APP(ERR_MISC_HEAP_FAIL);
            }
        }

        if (D_IS_OK(eStatus))
        {
            /* Create Task 3 — ProgManager */
            xResult = xTaskCreate(APL_TASK_ProgManager,
                                  "ProgManager",
                                  TASK_PROG_MANAGER_STACK_SIZE,
                                  D_NULL,
                                  TASK_PROG_MANAGER_PRIORITY,
                                  D_NULL);

            if (xResult != pdPASS)
            {
                eStatus = D_ERR_APP(ERR_MISC_HEAP_FAIL);
            }
        }

        if (D_IS_OK(eStatus))
        {
            /* Create Task 4 — StatMonitor (lowest priority) */
            xResult = xTaskCreate(APL_TASK_StatMonitor,
                                  "StatMonitor",
                                  TASK_STATUS_MONITOR_STACK_SIZE,
                                  D_NULL,
                                  TASK_STATUS_MONITOR_PRIORITY,
                                  &gxTask_StatMonitor);

            if (xResult != pdPASS)
            {
                eStatus = D_ERR_APP(ERR_MISC_HEAP_FAIL);
            }
        }

        if (D_IS_OK(eStatus))
        {
            gTASK_bInitialized = D_TRUE;
        }
    }

    return eStatus;
}

/*============================================================================
 * TASK 1 — CmdHandler
 *===========================================================================*/

/**
 * @brief  CmdHandler Task — owns TCP, routes all commands.
 */
void APL_TASK_CmdHandler(void *pvArgs)
{
    EStatus      eStatus      = ERR_STATUS_OK;
    AyarPacket_t stPacket;
    EIfaceID     eIfaceID     = E_IFACE_UNKNOWN;
    U32          u32BytesRcvd = 0u;
    TaskResult_t stResult;
    U32          u32TxLen     = 0u;

    D_UNUSED(pvArgs);

    /* Wait for TCP connection from GUI */
    while (APL_COMM_Accept() != ERR_STATUS_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(100u));
    }

    /* Main command processing loop */
    while (D_TRUE)
    {
        /* ── Step 1: Check for task results first (non-blocking) ── */
        if (xQueueReceive(gxQueue_CmdResult,
                          &stResult,
                          0u) == pdTRUE)
        {
            eStatus = APL_TASK_ProcessCmdResult(&stResult);
            if (D_IS_ERR(eStatus))
            {
                D_ERR_LOG(eStatus);
            }
        }

        /* ── Step 2: Receive next TCP packet from GUI ── */
        u32BytesRcvd = 0u;
        eStatus = APL_COMM_Recv(gau8CmdRxBuf,
                                APL_TASK_TCP_RX_BUF_SIZE,
                                &u32BytesRcvd);

        if (D_IS_ERR(eStatus))
        {
            /* Connection lost — close and wait for reconnect */
            APL_COMM_Close();

            /* Signal active tasks to abort */
            xSemaphoreGive(gxSem_Abort);

            /* Reset FW session */
            SVC_FWMG_Abort();

            /* Wait for reconnection */
            while (APL_COMM_Accept() != ERR_STATUS_OK)
            {
                vTaskDelay(pdMS_TO_TICKS(100u));
            }
        }
        else
        {
            /* ── Step 3: Parse Ayar packet ── */
            eStatus = DAL_PACK_Parse(gau8CmdRxBuf,
                                     u32BytesRcvd,
                                     &stPacket);

            if (D_IS_ERR(eStatus))
            {
                /* Bad packet — build and send NACK */
                u32TxLen = 0u;
                DAL_PACK_BuildNACK(&stPacket,
                                   eStatus,
                                   gau8CmdTxBuf,
                                   &u32TxLen);
                APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
                D_ERR_LOG(eStatus);
            }
            else
            {
                /* ── Step 4: Identify interface ── */
                eStatus = DAL_DATA_GetIfaceID(&stPacket, &eIfaceID);

                if (D_IS_ERR(eStatus))
                {
                    u32TxLen = 0u;
                    DAL_PACK_BuildNACK(&stPacket,
                                       eStatus,
                                       gau8CmdTxBuf,
                                       &u32TxLen);
                    APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
                }
                else
                {
                    /* ── Step 5: Route based on interface ID ── */
                    switch (eIfaceID)
                    {
                        case E_IFACE_SPIA:
                        case E_IFACE_SPIB:
                        case E_IFACE_I2CC:
                        case E_IFACE_PMBX:
                            eStatus = APL_TASK_HandleRegOp(&stPacket,
                                                           eIfaceID);
                            break;

                        case E_IFACE_FWRX:
                            eStatus = APL_TASK_HandleFWChunk(&stPacket);
                            break;

                        case E_IFACE_FWPG:
                            eStatus = APL_TASK_HandleFWProg(&stPacket);
                            break;

                        case E_IFACE_SYSC:
                            if (stPacket.u8Command == D_CMD_STATUS_REQ)
                            {
                                eStatus = APL_TASK_HandleStatusReq(&stPacket);
                            }
                            else if (stPacket.u8Command == D_CMD_ABORT)
                            {
                                eStatus = APL_TASK_HandleAbort();
                            }
                            else
                            {
                                eStatus = D_ERR_APP(ERR_APP_INVALID_CMD);
                            }
                            break;

                        default:
                            eStatus = D_ERR_APP(ERR_APP_INVALID_IFACE);
                            break;
                    }

                    if (D_IS_ERR(eStatus))
                    {
                        D_ERR_LOG_REPORT(eStatus, stPacket.u8SeqNum);
                    }
                }
            }
        }
    }
}

/*============================================================================
 * TASK 2 — StrgWriter
 *===========================================================================*/

/**
 * @brief  StrgWriter Task — writes FW chunks to storage.
 */
void APL_TASK_StrgWriter(void *pvArgs)
{
    FWWriteReq_t stWriteReq;
    TaskResult_t stResult;
    EStatus      eStatus    = ERR_STATUS_OK;

    D_UNUSED(pvArgs);

    while (D_TRUE)
    {
        /* Block until CmdHandler sends a chunk write request */
        if (xQueueReceive(gxQueue_FWChunk,
                          &stWriteReq,
                          portMAX_DELAY) == pdTRUE)
        {
            /* Check abort signal before processing */
            if (xSemaphoreTake(gxSem_Abort, 0u) == pdTRUE)
            {
                /* Abort received — discard chunk */
                xSemaphoreGive(gxMutex_PingPong);
                continue;
            }

            /* Write chunk to storage via SVC */
            eStatus = SVC_FWMG_StageChunk(stWriteReq.pu8ChunkData,
                                           stWriteReq.u32ChunkLen,
                                           stWriteReq.u32ChunkOffset);

            /* Build result to send back to CmdHandler */
            stResult.u8SeqNum = stWriteReq.u8SeqNum;

            if (D_IS_ERR(eStatus))
            {
                stResult.eType   = E_RESULT_STRG_WRITE_FAIL;
                stResult.eStatus = eStatus;
                D_ERR_LOG(eStatus);
            }
            else if (stWriteReq.bIsLastChunk == D_TRUE)
            {
                /* Last chunk — signal stage complete */
                eStatus = SVC_FWMG_StageComplete();

                if (D_IS_OK(eStatus))
                {
                    stResult.eType   = E_RESULT_STRG_XFER_DONE;
                    stResult.eStatus = ERR_STATUS_OK;
                }
                else
                {
                    stResult.eType   = E_RESULT_STRG_WRITE_FAIL;
                    stResult.eStatus = eStatus;
                }
            }
            else
            {
                stResult.eType   = E_RESULT_STRG_WRITE_OK;
                stResult.eStatus = ERR_STATUS_OK;
            }

            /* Send result to CmdHandler */
            xQueueSend(gxQueue_CmdResult, &stResult, portMAX_DELAY);
        }
    }
}

/*============================================================================
 * TASK 3 — ProgManager
 *===========================================================================*/

/**
 * @brief  ProgManager Task — DMA programming execution.
 */
void APL_TASK_ProgManager(void *pvArgs)
{
    TaskResult_t stResult;
    EStatus      eStatus     = ERR_STATUS_OK;
    U32          u32Progress = 0u;

    D_UNUSED(pvArgs);

    while (D_TRUE)
    {
        /* Block until CmdHandler signals programming start */
        xSemaphoreTake(gxSem_ProgStart, portMAX_DELAY);

        /* Check abort before starting */
        if (xSemaphoreTake(gxSem_Abort, 0u) == pdTRUE)
        {
            continue;
        }

        /* Send initial progress — 0% */
        stResult.eType      = E_RESULT_PROG_PROGRESS;
        stResult.eStatus    = ERR_STATUS_OK;
        stResult.u8SeqNum   = gstProgContext.u8SeqNum;
        stResult.u8Percent  = 0u;
        xQueueSend(gxQueue_CmdResult, &stResult, 0u);

        /* Execute programming based on flash target */
        if (gstProgContext.eFlashTarget == E_FLASH_PMOD1_PMOD2)
        {
            eStatus = SVC_FWMG_ProgramDual();
        }
        else
        {
            eStatus = SVC_FWMG_Program(gstProgContext.eFlashTarget);
        }

        /* Build and send final result to CmdHandler */
        stResult.u8SeqNum = gstProgContext.u8SeqNum;

        if (D_IS_OK(eStatus))
        {
            stResult.eType      = E_RESULT_PROG_DONE;
            stResult.eStatus    = ERR_STATUS_OK;
            stResult.u8Percent  = 100u;
        }
        else
        {
            stResult.eType      = E_RESULT_PROG_FAIL;
            stResult.eStatus    = eStatus;
            stResult.u8Percent  = (U8)u32Progress;
            D_ERR_LOG(eStatus);
        }

        xQueueSend(gxQueue_CmdResult, &stResult, portMAX_DELAY);
    }
}

/*============================================================================
 * TASK 4 — StatMonitor
 *===========================================================================*/

/**
 * @brief  StatMonitor Task — status collection and heartbeat.
 */
void APL_TASK_StatMonitor(void *pvArgs)
{
    TaskResult_t   stResult;
    U32            u32NotifyVal = 0u;
    BaseType_t     xNotified    = pdFALSE;

    D_UNUSED(pvArgs);

    while (D_TRUE)
    {
        /*
         * Wait for direct task notification from CmdHandler (STATUS_REQ)
         * OR timeout after 2 seconds (heartbeat trigger).
         */
        xNotified = xTaskNotifyWait(0u,
                                    0xFFFFFFFFu,
                                    &u32NotifyVal,
                                    pdMS_TO_TICKS(APL_TASK_HEARTBEAT_MS));

        /* Build current system status */
        APL_TASK_BuildSysStatus(&stResult.stSysStatus);

        if (xNotified == pdTRUE)
        {
            /* Solicited — STATUS_REQ from GUI */
            stResult.eType    = E_RESULT_STATUS_RSP;
            stResult.u8SeqNum = (U8)(u32NotifyVal & 0xFFu);
        }
        else
        {
            /* Unsolicited — 2s heartbeat */
            stResult.eType    = E_RESULT_HEARTBEAT;
            stResult.u8SeqNum = 0u;
        }

        stResult.eStatus = ERR_STATUS_OK;

        /* Send to CmdHandler for TCP transmission */
        xQueueSend(gxQueue_CmdResult, &stResult, 0u);
    }
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Handles register read/write for SPI-A/B, I2C, PMBus.
 *         Called directly in CmdHandler — short operation.
 */
static EStatus APL_TASK_HandleRegOp(const AyarPacket_t *parampstPacket,
                                    const EIfaceID      parameIfaceID)
{
    EStatus       eStatus    = ERR_STATUS_OK;
    RegOpParams_t stRegOp;
    U32           u32ReadData = 0u;
    U32           u32TxLen    = 0u;
    U8            u8ReadByte  = 0u;
    U8            au8DataBuf[8u];

    /* Extract register operation parameters */
    eStatus = DAL_DATA_ExtractRegOp(parampstPacket, &stRegOp);

    if (D_IS_OK(eStatus))
    {
        if (stRegOp.u8IsWrite == D_TRUE)
        {
            /* Write operation — call correct SVC function */
            switch (parameIfaceID)
            {
                case E_IFACE_SPIA:
                    eStatus = SVC_PRPH_SPIAWrite(stRegOp.u8RegAddr,
                                                  stRegOp.u32Data);
                    break;
                case E_IFACE_SPIB:
                    eStatus = SVC_PRPH_SPIBWrite(stRegOp.u8RegAddr,
                                                  stRegOp.u32Data);
                    break;
                case E_IFACE_I2CC:
                    eStatus = SVC_PRPH_I2CWrite(stRegOp.u8DevAddr,
                                                 stRegOp.u8RegAddr,
                                                 (U8)stRegOp.u32Data);
                    break;
                case E_IFACE_PMBX:
                    eStatus = SVC_PRPH_PMBusWrite(stRegOp.u8DevAddr,
                                                   stRegOp.u8RegAddr,
                                                   (U8)stRegOp.u32Data);
                    break;
                default:
                    eStatus = D_ERR_APP(ERR_APP_INVALID_IFACE);
                    break;
            }

            if (D_IS_OK(eStatus))
            {
                /* Write OK — send ACK */
                DAL_PACK_BuildACK(parampstPacket,
                                  gau8CmdTxBuf,
                                  &u32TxLen);
                eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            }
        }
        else
        {
            /* Read operation */
            switch (parameIfaceID)
            {
                case E_IFACE_SPIA:
                    eStatus = SVC_PRPH_SPIARead(stRegOp.u8RegAddr,
                                                 &u32ReadData);
                    break;
                case E_IFACE_SPIB:
                    eStatus = SVC_PRPH_SPIBRead(stRegOp.u8RegAddr,
                                                 &u32ReadData);
                    break;
                case E_IFACE_I2CC:
                    eStatus = SVC_PRPH_I2CRead(stRegOp.u8DevAddr,
                                                stRegOp.u8RegAddr,
                                                &u8ReadByte);
                    u32ReadData = (U32)u8ReadByte;
                    break;
                case E_IFACE_PMBX:
                    eStatus = SVC_PRPH_PMBusRead(stRegOp.u8DevAddr,
                                                  stRegOp.u8RegAddr,
                                                  &u8ReadByte);
                    u32ReadData = (U32)u8ReadByte;
                    break;
                default:
                    eStatus = D_ERR_APP(ERR_APP_INVALID_IFACE);
                    break;
            }

            if (D_IS_OK(eStatus))
            {
                /* Build register read response */
                AyarPacket_t stRspPacket = *parampstPacket;

                DAL_DATA_BuildRegResponse(stRegOp.u8RegAddr,
                                          u32ReadData,
                                          &stRspPacket,
                                          au8DataBuf,
                                          sizeof(au8DataBuf));

                DAL_PACK_Build(&stRspPacket,
                               gau8CmdTxBuf,
                               &u32TxLen);

                eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            }
        }
    }

    if (D_IS_ERR(eStatus))
    {
        /* Build and send NACK with error code */
        u32TxLen = 0u;
        DAL_PACK_BuildNACK(parampstPacket,
                           eStatus,
                           gau8CmdTxBuf,
                           &u32TxLen);
        APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
    }

    return eStatus;
}

/**
 * @brief  Handles FW chunk reception — queues to StrgWriter,
 *         waits for write confirmation, THEN sends ACK or NACK.
 *         Option B: ACK only sent AFTER storage write confirmed.
 *         Guarantees GUI never receives ACK for a failed write.
 */
static EStatus APL_TASK_HandleFWChunk(const AyarPacket_t *parampstPacket)
{
    EStatus         eStatus       = ERR_STATUS_OK;
    FWChunkParams_t stChunk;
    FWWriteReq_t    stWriteReq;
    TaskResult_t    stWriteResult;
    U32             u32TxLen      = 0u;

    /* Extract FW chunk parameters from packet payload */
    eStatus = DAL_DATA_ExtractFWChunk(parampstPacket, &stChunk);

    if (D_IS_OK(eStatus))
    {
        /* Start new session on first chunk (offset = 0) */
        if (stChunk.u32ChunkOffset == 0u)
        {
            DAL_PACK_ResetSeqNum();
            eStatus = SVC_FWMG_StartSession(stChunk.u32TotalFWSize);
        }
    }

    if (D_IS_OK(eStatus))
    {
        /* Build write request for StrgWriter */
        stWriteReq.pu8ChunkData   = stChunk.pu8ChunkData;
        stWriteReq.u32ChunkLen    = stChunk.u32ChunkLen;
        stWriteReq.u32ChunkOffset = stChunk.u32ChunkOffset;
        stWriteReq.u32TotalFWSize = stChunk.u32TotalFWSize;
        stWriteReq.u8SeqNum       = parampstPacket->u8SeqNum;
        stWriteReq.bIsLastChunk   =
            ((stChunk.u32ChunkOffset + stChunk.u32ChunkLen) >=
              stChunk.u32TotalFWSize) ? D_TRUE : D_FALSE;

        /* Send chunk to StrgWriter */
        if (xQueueSend(gxQueue_FWChunk,
                       &stWriteReq,
                       pdMS_TO_TICKS(D_EMMC_WRITE_TIMEOUT_MS)) != pdTRUE)
        {
            eStatus = D_ERR_APP(ERR_APP_FW_STAGE_FAIL);
        }
    }

    if (D_IS_OK(eStatus))
    {
        /*
         * OPTION B — Wait for StrgWriter write confirmation.
         * CmdHandler blocks here until StrgWriter reports result.
         * ACK or NACK sent ONLY after confirmed write result.
         * Guaranteed correct — GUI never receives ACK for failed write.
         */
        if (xQueueReceive(gxQueue_CmdResult,
                          &stWriteResult,
                          pdMS_TO_TICKS(D_EMMC_WRITE_TIMEOUT_MS)) == pdTRUE)
        {
            if ((stWriteResult.eType   == E_RESULT_STRG_WRITE_OK) ||
                (stWriteResult.eType   == E_RESULT_STRG_XFER_DONE))
            {
                /* Write confirmed — send ACK to GUI */
                u32TxLen = 0u;
                DAL_PACK_BuildACK(parampstPacket,
                                  gau8CmdTxBuf,
                                  &u32TxLen);
                eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);

                /* If last chunk — send XFER_DONE after ACK */
                if (stWriteResult.eType == E_RESULT_STRG_XFER_DONE)
                {
                    u32TxLen = 0u;
                    DAL_PACK_BuildXferDone(parampstPacket->u8SeqNum,
                                           gau8CmdTxBuf,
                                           &u32TxLen);
                    APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
                }
            }
            else
            {
                /* Write failed — send NACK with error code */
                eStatus = stWriteResult.eStatus;
                u32TxLen = 0u;
                DAL_PACK_BuildNACK(parampstPacket,
                                   eStatus,
                                   gau8CmdTxBuf,
                                   &u32TxLen);
                APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
                D_ERR_LOG(eStatus);
            }
        }
        else
        {
            /* Timeout waiting for StrgWriter — send NACK */
            eStatus = D_ERR_APP(ERR_APP_FW_STAGE_FAIL);
            u32TxLen = 0u;
            DAL_PACK_BuildNACK(parampstPacket,
                               eStatus,
                               gau8CmdTxBuf,
                               &u32TxLen);
            APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            D_ERR_LOG(eStatus);
        }
    }
    else
    {
        /* Extraction or session start failed — send NACK */
        u32TxLen = 0u;
        DAL_PACK_BuildNACK(parampstPacket,
                           eStatus,
                           gau8CmdTxBuf,
                           &u32TxLen);
        APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
    }

    return eStatus;
}

/**
 * @brief  Handles FW program command — signals ProgManager.
 */
static EStatus APL_TASK_HandleFWProg(const AyarPacket_t *parampstPacket)
{
    EStatus        eStatus  = ERR_STATUS_OK;
    FWProgParams_t stProg;

    eStatus = DAL_DATA_ExtractFWProg(parampstPacket, &stProg);

    if (D_IS_OK(eStatus))
    {
        /* Store context for ProgManager to read */
        gstProgContext.eFlashTarget  = stProg.eFlashTarget;
        gstProgContext.u8SeqNum      = parampstPacket->u8SeqNum;

        /* Signal ProgManager to start */
        xSemaphoreGive(gxSem_ProgStart);

        /* CmdHandler goes back to listening immediately */
        /* ProgManager will send result via gxQueue_CmdResult */
    }
    else
    {
        U32 u32TxLen = 0u;
        DAL_PACK_BuildNACK(parampstPacket,
                           eStatus,
                           gau8CmdTxBuf,
                           &u32TxLen);
        APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
    }

    return eStatus;
}

/**
 * @brief  Handles STATUS_REQ — notifies StatMonitor.
 */
static EStatus APL_TASK_HandleStatusReq(const AyarPacket_t *parampstPacket)
{
    EStatus eStatus = ERR_STATUS_OK;

    /* Notify StatMonitor — pass SeqNum in notification value */
    if (gxTask_StatMonitor != D_NULL)
    {
        xTaskNotify(gxTask_StatMonitor,
                    (U32)parampstPacket->u8SeqNum,
                    eSetValueWithOverwrite);
    }
    else
    {
        eStatus = D_ERR_APP(ERR_APP_TASK_NOTIFY);
    }

    return eStatus;
}

/**
 * @brief  Handles ABORT command — signals active tasks.
 */
static EStatus APL_TASK_HandleAbort(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    /* Signal StrgWriter or ProgManager to stop */
    xSemaphoreGive(gxSem_Abort);

    /* Abort FW session in SVC */
    SVC_FWMG_Abort();

    /* Release Ping-Pong mutex if held */
    xSemaphoreGive(gxMutex_PingPong);

    return eStatus;
}

/**
 * @brief  Processes a result received from task result queue.
 *         Builds appropriate response packet and sends to GUI.
 */
static EStatus APL_TASK_ProcessCmdResult(const TaskResult_t *parampstResult)
{
    EStatus eStatus  = ERR_STATUS_OK;
    U32     u32TxLen = 0u;

    switch (parampstResult->eType)
    {
        case E_RESULT_STRG_WRITE_OK:
            /*
             * Write OK result consumed directly in HandleFWChunk.
             * Should not arrive here in normal flow.
             * No action needed.
             */
            break;

        case E_RESULT_STRG_WRITE_FAIL:
            /* Write failed — consumed in HandleFWChunk — no action here */
            break;

        case E_RESULT_STRG_XFER_DONE:
            /*
             * Transfer done consumed directly in HandleFWChunk.
             * Should not arrive here in normal flow.
             * No action needed.
             */
            break;

        case E_RESULT_PROG_DONE:
            /* Programming complete */
            DAL_PACK_BuildProgDone(gau8CmdTxBuf, &u32TxLen);
            eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            break;

        case E_RESULT_PROG_FAIL:
            /* Programming failed */
            DAL_PACK_BuildProgFail(parampstResult->eStatus,
                                   gau8CmdTxBuf,
                                   &u32TxLen);
            eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            break;

        case E_RESULT_PROG_PROGRESS:
            /* Progress update */
            DAL_PACK_BuildProgress(parampstResult->u8Percent,
                                   (U8)E_SYS_STATE_PROGRAMMING,
                                   gau8CmdTxBuf,
                                   &u32TxLen);
            eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            break;

        case E_RESULT_STATUS_RSP:
            /* Solicited status response */
            DAL_PACK_BuildStatusRsp(&parampstResult->stSysStatus,
                                    parampstResult->u8SeqNum,
                                    gau8CmdTxBuf,
                                    &u32TxLen);
            eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            break;

        case E_RESULT_HEARTBEAT:
            /* Unsolicited heartbeat */
            DAL_PACK_BuildHeartbeat(&parampstResult->stSysStatus,
                                    gau8CmdTxBuf,
                                    &u32TxLen);
            eStatus = APL_TASK_SendResponse(gau8CmdTxBuf, u32TxLen);
            break;

        default:
            eStatus = D_ERR_APP(ERR_APP_INVALID_CMD);
            break;
    }

    return eStatus;
}

/**
 * @brief  Sends response buffer via APL_COMM_Send.
 */
static EStatus APL_TASK_SendResponse(const U8  *parampu8Buf,
                                     const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampu8Buf != D_NULL) && (paramu32Len > 0u))
    {
        eStatus = APL_COMM_Send(parampu8Buf, paramu32Len);
    }

    return eStatus;
}

/**
 * @brief  Builds SystemStatus_t from current session state.
 */
static void APL_TASK_BuildSysStatus(SystemStatus_t *parampstStatus)
{
    FWMGSession_t stSession;

    if (parampstStatus != D_NULL)
    {
        /* Get FW session state from SVC */
        SVC_FWMG_GetSession(&stSession);

        /* Map session state to system state */
        parampstStatus->eSysState          = (ESysState)stSession.eState;
        parampstStatus->u32FWTotalSize     = stSession.u32TotalFWSize;
        parampstStatus->u32FWReceivedBytes = stSession.u32ReceivedBytes;
        parampstStatus->u32ChunksReceived  = stSession.u32ChunksReceived;
        parampstStatus->u32TotalChunks     = stSession.u32TotalChunks;
        parampstStatus->u8FlashTarget      = (U8)stSession.eFlashTarget;
        parampstStatus->u32LastError       = ERR_STATUS_OK;

        /* Calculate progress percent */
        parampstStatus->u8ProgPercent =
            APL_TASK_CalcProgPercent(stSession.u32ReceivedBytes,
                                     stSession.u32TotalFWSize);

        /* Active peripherals bitmask */
        parampstStatus->u8ActivePeriphs =
            D_PERIPH_SPIA_ACTIVE |
            D_PERIPH_SPIB_ACTIVE |
            D_PERIPH_I2CC_ACTIVE |
            D_PERIPH_PMBX_ACTIVE;
    }
}

/**
 * @brief  Calculates programming progress percentage.
 */
static U8 APL_TASK_CalcProgPercent(const U32 paramu32BytesDone,
                                   const U32 paramu32Total)
{
    U8 u8Percent = 0u;

    if (paramu32Total > 0u)
    {
        u8Percent = (U8)((paramu32BytesDone * 100u) / paramu32Total);

        if (u8Percent > 100u)
        {
            u8Percent = 100u;
        }
    }

    return u8Percent;
}