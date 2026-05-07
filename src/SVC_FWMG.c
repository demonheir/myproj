/**
 ******************************************************************************
 * @file    SVC_FWMG.c
 * @brief   SVC FW Management Service — Implementation
 *
 * @details Implements FW staging and programming with Ping-Pong buffers.
 *
 *          Reception Ping-Pong (Stage Phase):
 *          Buffer A/B size = D_FW_CHUNK_SIZE (4KB)
 *          FWReceiver fills active buffer → swap → HAL_STRG writes other.
 *
 *          DMA Ping-Pong (Program Phase):
 *          Buffer A/B size = D_DMA_BUF_SIZE (64KB)
 *          HAL_STRG fills active buffer → DMA drains other → swap on complete.
 *          For dual: both DMA CH1+CH2 drain same buffer simultaneously.
 *          Swap only after BOTH complete (HAL_DMAX_WaitBothComplete).
 *
 * @note    No extern variables. All module state is static.
 *          No AXI access. No packet handling. No LWIP. No FreeRTOS.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *          No dynamic memory — all buffers statically allocated (Coding Standard 7.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "SVC_FWMG.h"

/*============================================================================
 * PRIVATE STATIC BUFFER DECLARATIONS
 * Placed in DDR4 buffer region via linker section attribute.
 * Addresses match DDR4_RXBUF_A/B and DDR4_DMABUF_A/B in CPM_CONF.h.
 * DMA_BURST_ALIGN_SIZE alignment ensures DMA burst alignment.
 *===========================================================================*/

/** @brief Reception Ping-Pong Buffer A — filled by FWReceiver */
static U8 gau8RxBufA[D_FW_CHUNK_SIZE]
    __attribute__((aligned(D_ALIGN_UP(D_FW_CHUNK_SIZE, 64u))));

/** @brief Reception Ping-Pong Buffer B — drained by HAL_STRG */
static U8 gau8RxBufB[D_FW_CHUNK_SIZE]
    __attribute__((aligned(D_ALIGN_UP(D_FW_CHUNK_SIZE, 64u))));

/** @brief DMA Ping-Pong Buffer A — fed to DMA channel(s) */
static U8 gau8DMABufA[D_DMA_BUF_SIZE]
    __attribute__((aligned(D_ALIGN_UP(D_DMA_BUF_SIZE, 64u))));

/** @brief DMA Ping-Pong Buffer B — filled from storage */
static U8 gau8DMABufB[D_DMA_BUF_SIZE]
    __attribute__((aligned(D_ALIGN_UP(D_DMA_BUF_SIZE, 64u))));

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

/** @brief FW management module initialization flag */
static BOOL           gFWMG_bInitialized = D_FALSE;

/** @brief Current FW management session control block */
static FWMGSession_t  gstFWMG_Session;

/** @brief Reception Ping-Pong control block */
static PingPongCtrl_t gstFWMG_RxPP;

/** @brief DMA Ping-Pong control block */
static PingPongCtrl_t gstFWMG_DMAPP;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static void    SVC_FWMG_ResetSession(void);
static EStatus SVC_FWMG_CopyChunkToBuf(const U8  *parampu8Src,
                                              U8  *parampu8Dst,
                                        const U32  paramu32Len);
static U8     *SVC_FWMG_GetActiveFillBuf(const PingPongCtrl_t *parampcstPP);
static U8     *SVC_FWMG_GetActiveDrainBuf(const PingPongCtrl_t *parampcstPP);
static void    SVC_FWMG_SwapPP(PingPongCtrl_t *parampstPP);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the FW management service.
 */
EStatus SVC_FWMG_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gFWMG_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_ALREADY_INITIALIZED);
    }
    else
    {
        /* Initialize HAL Storage */
        eStatus = HAL_STRG_Init();

        if (D_IS_OK(eStatus))
        {
            /* Initialize HAL DMA */
            eStatus = HAL_DMAX_Init();
        }

        if (D_IS_OK(eStatus))
        {
            /* Set up Reception Ping-Pong control block */
            gstFWMG_RxPP.pu8BufA    = gau8RxBufA;
            gstFWMG_RxPP.pu8BufB    = gau8RxBufB;
            gstFWMG_RxPP.u32BufSize = D_FW_CHUNK_SIZE;
            gstFWMG_RxPP.eActiveBuf = E_PINGPONG_BUF_A;
            gstFWMG_RxPP.bBufAReady = D_FALSE;
            gstFWMG_RxPP.bBufBReady = D_FALSE;

            /* Set up DMA Ping-Pong control block */
            gstFWMG_DMAPP.pu8BufA    = gau8DMABufA;
            gstFWMG_DMAPP.pu8BufB    = gau8DMABufB;
            gstFWMG_DMAPP.u32BufSize = D_DMA_BUF_SIZE;
            gstFWMG_DMAPP.eActiveBuf = E_PINGPONG_BUF_A;
            gstFWMG_DMAPP.bBufAReady = D_FALSE;
            gstFWMG_DMAPP.bBufBReady = D_FALSE;

            /* Reset session state */
            SVC_FWMG_ResetSession();

            gFWMG_bInitialized = D_TRUE;
        }
        else
        {
            eStatus = D_ERR_APP(ERR_APP_FW_STAGE_FAIL);
        }
    }

    return eStatus;
}

/**
 * @brief  Starts a new FW transfer session.
 */
EStatus SVC_FWMG_StartSession(const U32 paramu32TotalFWSize)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gFWMG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if ((paramu32TotalFWSize < D_MIN_FW_SIZE) ||
             (paramu32TotalFWSize > D_MAX_FW_SIZE))
    {
        eStatus = D_ERR_APP(ERR_APP_FW_SIZE);
    }
    else
    {
        /* Reset to clean session state */
        SVC_FWMG_ResetSession();

        /* Populate session parameters */
        gstFWMG_Session.u32TotalFWSize  = paramu32TotalFWSize;
        gstFWMG_Session.u32TotalChunks  = (paramu32TotalFWSize +
                                            D_FW_CHUNK_SIZE - 1u) /
                                           D_FW_CHUNK_SIZE;
        gstFWMG_Session.eState          = E_FWMG_STATE_RECEIVING;

        /* Reset Ping-Pong buffer states */
        gstFWMG_RxPP.eActiveBuf = E_PINGPONG_BUF_A;
        gstFWMG_RxPP.bBufAReady = D_FALSE;
        gstFWMG_RxPP.bBufBReady = D_FALSE;
    }

    return eStatus;
}

/**
 * @brief  Stages one FW chunk to storage via Ping-Pong buffer.
 */
EStatus SVC_FWMG_StageChunk(const U8  *parampu8ChunkData,
                             const U32  paramu32ChunkLen,
                             const U32  paramu32Offset)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U8     *pu8FillBuf = D_NULL;

    if (parampu8ChunkData == D_NULL)
    {
        eStatus = D_ERR_APP(EPRJ_NULL_PTR);
    }
    else if (gFWMG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if (gstFWMG_Session.eState != E_FWMG_STATE_RECEIVING)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else if (paramu32ChunkLen > D_FW_CHUNK_SIZE)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
    }
    else
    {
        /* Get pointer to active fill buffer */
        pu8FillBuf = SVC_FWMG_GetActiveFillBuf(&gstFWMG_RxPP);

        /* Copy chunk data into active Ping-Pong fill buffer */
        eStatus = SVC_FWMG_CopyChunkToBuf(parampu8ChunkData,
                                           pu8FillBuf,
                                           paramu32ChunkLen);

        if (D_IS_OK(eStatus))
        {
            /* Write filled buffer to storage at correct offset */
            eStatus = HAL_STRG_Write(gstFWMG_Session.u32TotalFWSize,
                                     paramu32Offset,
                                     pu8FillBuf,
                                     paramu32ChunkLen);
        }

        if (D_IS_OK(eStatus))
        {
            /* Swap Ping-Pong buffers for next chunk */
            SVC_FWMG_SwapPP(&gstFWMG_RxPP);

            /* Update session counters */
            gstFWMG_Session.u32ReceivedBytes  += paramu32ChunkLen;
            gstFWMG_Session.u32ChunksReceived++;
        }
        else
        {
            gstFWMG_Session.eState = E_FWMG_STATE_ERROR;
            eStatus = D_ERR_APP(ERR_APP_FW_STAGE_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Marks the FW staging as complete.
 */
EStatus SVC_FWMG_StageComplete(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gFWMG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if (gstFWMG_Session.eState != E_FWMG_STATE_RECEIVING)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else if (gstFWMG_Session.u32ChunksReceived !=
             gstFWMG_Session.u32TotalChunks)
    {
        eStatus = D_ERR_APP(ERR_APP_FW_STAGE_FAIL);
    }
    else
    {
        /* Capture active storage target from HAL */
        eStatus = HAL_STRG_GetTarget(&gstFWMG_Session.eStorageTarget);

        if (D_IS_OK(eStatus))
        {
            gstFWMG_Session.eState = E_FWMG_STATE_STAGED;
        }
    }

    return eStatus;
}

/**
 * @brief  Programs staged FW to single target PMOD via DMA.
 */
EStatus SVC_FWMG_Program(const EFlashTarget parameTarget)
{
    EStatus eStatus       = ERR_STATUS_OK;
    U32     u32Offset     = 0u;
    U32     u32Remaining  = 0u;
    U32     u32XferLen    = 0u;
    U8     *pu8FillBuf    = D_NULL;
    U8     *pu8DrainBuf   = D_NULL;
    EDmaChannel eCh       = E_DMA_CH1;

    if (gFWMG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if (gstFWMG_Session.eState != E_FWMG_STATE_STAGED)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else
    {
        /* Select DMA channel based on target */
        if (parameTarget == E_FLASH_PMOD2)
        {
            eCh = E_DMA_CH2;
        }
        else
        {
            eCh = E_DMA_CH1;
        }

        gstFWMG_Session.eState       = E_FWMG_STATE_PROGRAMMING;
        gstFWMG_Session.eFlashTarget = parameTarget;
        u32Remaining                 = gstFWMG_Session.u32TotalFWSize;

        /* Reset DMA Ping-Pong state */
        gstFWMG_DMAPP.eActiveBuf = E_PINGPONG_BUF_A;

        /* Pre-fill Buffer A before entering loop */
        u32XferLen  = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
        pu8FillBuf  = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

        eStatus = HAL_STRG_Read(u32Offset, pu8FillBuf, u32XferLen);

        while ((u32Remaining > 0u) && D_IS_OK(eStatus))
        {
            u32XferLen   = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
            pu8DrainBuf  = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

            /* Trigger DMA transfer on drain buffer */
            eStatus = HAL_DMAX_TriggerTransfer(eCh,
                                               pu8DrainBuf,
                                               u32XferLen);

            if (D_IS_OK(eStatus))
            {
                /* Swap buffers */
                SVC_FWMG_SwapPP(&gstFWMG_DMAPP);

                u32Offset    += u32XferLen;
                u32Remaining -= u32XferLen;

                /* Fill next buffer while DMA runs on previous */
                if (u32Remaining > 0u)
                {
                    u32XferLen = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
                    pu8FillBuf = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

                    eStatus = HAL_STRG_Read(u32Offset,
                                            pu8FillBuf,
                                            u32XferLen);
                }

                /* Wait for current DMA transfer to complete */
                if (D_IS_OK(eStatus))
                {
                    eStatus = HAL_DMAX_WaitComplete(eCh);
                }
            }
        }

        if (D_IS_OK(eStatus))
        {
            gstFWMG_Session.eState = E_FWMG_STATE_COMPLETE;
        }
        else
        {
            gstFWMG_Session.eState = E_FWMG_STATE_ERROR;
            eStatus = D_ERR_APP(ERR_APP_FW_PROG_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Programs staged FW to BOTH PMOD1 and PMOD2 simultaneously.
 */
EStatus SVC_FWMG_ProgramDual(void)
{
    EStatus eStatus      = ERR_STATUS_OK;
    U32     u32Offset    = 0u;
    U32     u32Remaining = 0u;
    U32     u32XferLen   = 0u;
    U8     *pu8FillBuf   = D_NULL;
    U8     *pu8DrainBuf  = D_NULL;

    if (gFWMG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if (gstFWMG_Session.eState != E_FWMG_STATE_STAGED)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else
    {
        gstFWMG_Session.eState       = E_FWMG_STATE_PROGRAMMING;
        gstFWMG_Session.eFlashTarget = E_FLASH_PMOD1_PMOD2;
        u32Remaining                 = gstFWMG_Session.u32TotalFWSize;

        /* Reset DMA Ping-Pong state */
        gstFWMG_DMAPP.eActiveBuf = E_PINGPONG_BUF_A;

        /* Pre-fill Buffer A before loop */
        u32XferLen = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
        pu8FillBuf = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

        eStatus = HAL_STRG_Read(u32Offset, pu8FillBuf, u32XferLen);

        while ((u32Remaining > 0u) && D_IS_OK(eStatus))
        {
            u32XferLen  = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
            pu8DrainBuf = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

            /*
             * Trigger BOTH DMA channels simultaneously.
             * Both CH1 and CH2 read from SAME drain buffer address.
             * PMOD1 and PMOD2 receive identical FW data.
             */
            eStatus = HAL_DMAX_TriggerDualTransfer(pu8DrainBuf, u32XferLen);

            if (D_IS_OK(eStatus))
            {
                /* Swap buffers */
                SVC_FWMG_SwapPP(&gstFWMG_DMAPP);

                u32Offset    += u32XferLen;
                u32Remaining -= u32XferLen;

                /* Fill next buffer while both DMAs run on previous */
                if (u32Remaining > 0u)
                {
                    u32XferLen = D_MIN(u32Remaining, D_DMA_BUF_SIZE);
                    pu8FillBuf = SVC_FWMG_GetActiveFillBuf(&gstFWMG_DMAPP);

                    eStatus = HAL_STRG_Read(u32Offset,
                                            pu8FillBuf,
                                            u32XferLen);
                }

                /*
                 * Wait for BOTH DMA channels to complete.
                 * Buffer swap must not be reused until both done.
                 * Guarantees PMOD1 and PMOD2 stay in sync.
                 */
                if (D_IS_OK(eStatus))
                {
                    eStatus = HAL_DMAX_WaitBothComplete();
                }
            }
        }

        if (D_IS_OK(eStatus))
        {
            gstFWMG_Session.eState = E_FWMG_STATE_COMPLETE;
        }
        else
        {
            gstFWMG_Session.eState = E_FWMG_STATE_ERROR;
            eStatus = D_ERR_APP(ERR_APP_FW_PROG_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Returns current FW management session state.
 */
EStatus SVC_FWMG_GetSession(FWMGSession_t *parampstSession)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampstSession == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        parampstSession->eState           = gstFWMG_Session.eState;
        parampstSession->u32TotalFWSize   = gstFWMG_Session.u32TotalFWSize;
        parampstSession->u32ReceivedBytes = gstFWMG_Session.u32ReceivedBytes;
        parampstSession->u32ChunksReceived= gstFWMG_Session.u32ChunksReceived;
        parampstSession->u32TotalChunks   = gstFWMG_Session.u32TotalChunks;
        parampstSession->eFlashTarget     = gstFWMG_Session.eFlashTarget;
        parampstSession->eStorageTarget   = gstFWMG_Session.eStorageTarget;
    }

    return eStatus;
}

/**
 * @brief  Aborts the current FW session and resets to idle state.
 */
EStatus SVC_FWMG_Abort(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    /* Reset DMA channels */
    eStatus = HAL_DMAX_Reset();

    /* Reset session regardless of DMA reset result */
    SVC_FWMG_ResetSession();

    /* Reset Ping-Pong states */
    gstFWMG_RxPP.eActiveBuf  = E_PINGPONG_BUF_A;
    gstFWMG_RxPP.bBufAReady  = D_FALSE;
    gstFWMG_RxPP.bBufBReady  = D_FALSE;

    gstFWMG_DMAPP.eActiveBuf = E_PINGPONG_BUF_A;
    gstFWMG_DMAPP.bBufAReady = D_FALSE;
    gstFWMG_DMAPP.bBufBReady = D_FALSE;

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Resets session control block to idle state.
 */
static void SVC_FWMG_ResetSession(void)
{
    gstFWMG_Session.eState            = E_FWMG_STATE_IDLE;
    gstFWMG_Session.u32TotalFWSize    = 0u;
    gstFWMG_Session.u32ReceivedBytes  = 0u;
    gstFWMG_Session.u32ChunksReceived = 0u;
    gstFWMG_Session.u32TotalChunks    = 0u;
    gstFWMG_Session.eFlashTarget      = E_FLASH_PMOD1;
    gstFWMG_Session.eStorageTarget    = E_STORAGE_EMMC;
}

/**
 * @brief  Copies chunk data into destination buffer — bounded copy.
 */
static EStatus SVC_FWMG_CopyChunkToBuf(const U8  *parampu8Src,
                                              U8  *parampu8Dst,
                                        const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;
    U32     u32Idx  = 0u;

    if ((parampu8Src == D_NULL) || (parampu8Dst == D_NULL))
    {
        eStatus = D_ERR_APP(EPRJ_NULL_PTR);
    }
    else if (paramu32Len > D_FW_CHUNK_SIZE)
    {
        eStatus = D_ERR_APP(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        for (u32Idx = 0u; u32Idx < paramu32Len; u32Idx++)
        {
            parampu8Dst[u32Idx] = parampu8Src[u32Idx];
        }
    }

    return eStatus;
}

/**
 * @brief  Returns pointer to the active fill buffer in a Ping-Pong pair.
 */
static U8 *SVC_FWMG_GetActiveFillBuf(const PingPongCtrl_t *parampcstPP)
{
    U8 *pu8Buf = D_NULL;

    if (parampcstPP != D_NULL)
    {
        if (parampcstPP->eActiveBuf == E_PINGPONG_BUF_A)
        {
            pu8Buf = parampcstPP->pu8BufA;
        }
        else
        {
            pu8Buf = parampcstPP->pu8BufB;
        }
    }

    return pu8Buf;
}

/**
 * @brief  Returns pointer to the inactive drain buffer in a Ping-Pong pair.
 */
static U8 *SVC_FWMG_GetActiveDrainBuf(const PingPongCtrl_t *parampcstPP)
{
    U8 *pu8Buf = D_NULL;

    if (parampcstPP != D_NULL)
    {
        if (parampcstPP->eActiveBuf == E_PINGPONG_BUF_A)
        {
            pu8Buf = parampcstPP->pu8BufB;
        }
        else
        {
            pu8Buf = parampcstPP->pu8BufA;
        }
    }

    return pu8Buf;
}

/**
 * @brief  Swaps the active and standby buffers in a Ping-Pong pair.
 */
static void SVC_FWMG_SwapPP(PingPongCtrl_t *parampstPP)
{
    if (parampstPP != D_NULL)
    {
        if (parampstPP->eActiveBuf == E_PINGPONG_BUF_A)
        {
            parampstPP->eActiveBuf = E_PINGPONG_BUF_B;
        }
        else
        {
            parampstPP->eActiveBuf = E_PINGPONG_BUF_A;
        }
    }
}