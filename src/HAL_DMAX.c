/**
 ******************************************************************************
 * @file    HAL_DMAX.c
 * @brief   HAL DMA — Implementation
 *
 * @details Implements AXI DMA channel control for single and dual
 *          channel FW programming transfers.
 *          Dual channel: both CH1 and CH2 read same source buffer
 *          simultaneously — feeding PMOD1 and PMOD2 in sync.
 *
 * @note    No extern variables. All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *          RMW discipline for all register bit ops (Coding Standard 10.4).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "HAL_DMAX.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief DMA channel 1 register block offset from DMA base */
#define HAL_DMAX_CH1_OFFSET             (0x00u)

/** @brief DMA channel 2 register block offset from DMA base */
#define HAL_DMAX_CH2_OFFSET             (0x30u)

/** @brief DMA control register offset within channel block */
#define HAL_DMAX_REG_CTRL               (0x00u)

/** @brief DMA status register offset within channel block */
#define HAL_DMAX_REG_STATUS             (0x04u)

/** @brief DMA source address register offset */
#define HAL_DMAX_REG_SRC_ADDR           (0x08u)

/** @brief DMA transfer length register offset */
#define HAL_DMAX_REG_LENGTH             (0x10u)

/** @brief DMA reset register offset */
#define HAL_DMAX_REG_RESET              (0x20u)

/** @brief DMA control — run bit */
#define HAL_DMAX_CTRL_RUN_BIT           (0u)

/** @brief DMA control — reset bit */
#define HAL_DMAX_CTRL_RESET_BIT         (2u)

/** @brief DMA status — idle bit */
#define HAL_DMAX_STATUS_IDLE_BIT        (1u)

/** @brief DMA status — complete bit */
#define HAL_DMAX_STATUS_COMPLETE_BIT    (4u)

/** @brief DMA status — error bit */
#define HAL_DMAX_STATUS_ERR_BIT         (6u)

/** @brief DMA reset value */
#define HAL_DMAX_RESET_VAL              (0x00000004u)

/** @brief DMA busy poll timeout count */
#define HAL_DMAX_TIMEOUT_COUNT          (100000u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gDMAX_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_DMAX_WaitChannel(const U32 paramu32ChOffset);
static U32     HAL_DMAX_GetChOffset(const EDmaChannel parameCh);
static U32     HAL_DMAX_ReadAXIReg(const U32 paramu32Offset);
static void    HAL_DMAX_WriteAXIReg(const U32 paramu32Offset,
                                    const U32 paramu32Value);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the AXI DMA controller.
 */
EStatus HAL_DMAX_Init(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gDMAX_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        /* Reset both DMA channels */
        u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RESET_BIT);
        HAL_DMAX_WriteAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_CTRL, u32RegVal);

        u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RESET_BIT);
        HAL_DMAX_WriteAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_CTRL, u32RegVal);

        gDMAX_bInitialized = D_TRUE;
    }

    return eStatus;
}

/**
 * @brief  Triggers a DMA transfer on a single channel.
 */
EStatus HAL_DMAX_TriggerTransfer(const EDmaChannel  parameCh,
                                       U8          *parampu8SrcBuf,
                                 const U32          paramu32Len)
{
    EStatus eStatus      = ERR_STATUS_OK;
    U32     u32ChOffset  = 0u;
    U32     u32RegVal    = 0u;

    if (parampu8SrcBuf == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if ((paramu32Len == 0u) || (paramu32Len > D_DMA_BUF_SIZE))
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else if (gDMAX_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        u32ChOffset = HAL_DMAX_GetChOffset(parameCh);

        /* Check channel is idle before triggering */
        u32RegVal = HAL_DMAX_ReadAXIReg(u32ChOffset + HAL_DMAX_REG_STATUS);

        if (D_BIT_READ(u32RegVal, HAL_DMAX_STATUS_IDLE_BIT) != 1u)
        {
            eStatus = D_ERR_HAL(ERR_HAL_DMA_BUSY);
        }
        else
        {
            /* Write source address and length */
            HAL_DMAX_WriteAXIReg(u32ChOffset + HAL_DMAX_REG_SRC_ADDR,
                                 (U32)parampu8SrcBuf);
            HAL_DMAX_WriteAXIReg(u32ChOffset + HAL_DMAX_REG_LENGTH,
                                 paramu32Len);

            /* RMW — set RUN bit to start transfer */
            u32RegVal = HAL_DMAX_ReadAXIReg(u32ChOffset + HAL_DMAX_REG_CTRL);
            D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RUN_BIT);
            HAL_DMAX_WriteAXIReg(u32ChOffset + HAL_DMAX_REG_CTRL, u32RegVal);
        }
    }

    return eStatus;
}

/**
 * @brief  Triggers simultaneous DMA transfers on both CH1 and CH2.
 */
EStatus HAL_DMAX_TriggerDualTransfer(U8        *parampu8SrcBuf,
                                     const U32  paramu32Len)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;
    U32     u32Ch1Status = 0u;
    U32     u32Ch2Status = 0u;

    if (parampu8SrcBuf == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if ((paramu32Len == 0u) || (paramu32Len > D_DMA_BUF_SIZE))
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else if (gDMAX_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /* Check BOTH channels are idle before triggering */
        u32Ch1Status = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH1_OFFSET +
                                            HAL_DMAX_REG_STATUS);
        u32Ch2Status = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH2_OFFSET +
                                            HAL_DMAX_REG_STATUS);

        if ((D_BIT_READ(u32Ch1Status, HAL_DMAX_STATUS_IDLE_BIT) != 1u) ||
            (D_BIT_READ(u32Ch2Status, HAL_DMAX_STATUS_IDLE_BIT) != 1u))
        {
            eStatus = D_ERR_HAL(ERR_HAL_DMA_BUSY);
        }
        else
        {
            /* Load SAME source address into BOTH channels */
            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_SRC_ADDR,
                                 (U32)parampu8SrcBuf);
            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_LENGTH,
                                 paramu32Len);

            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_SRC_ADDR,
                                 (U32)parampu8SrcBuf);
            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_LENGTH,
                                 paramu32Len);

            /* RMW CH1 — set RUN bit */
            u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH1_OFFSET +
                                             HAL_DMAX_REG_CTRL);
            D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RUN_BIT);
            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_CTRL,
                                 u32RegVal);

            /* RMW CH2 — set RUN bit immediately after CH1 */
            u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH2_OFFSET +
                                             HAL_DMAX_REG_CTRL);
            D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RUN_BIT);
            HAL_DMAX_WriteAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_CTRL,
                                 u32RegVal);
        }
    }

    return eStatus;
}

/**
 * @brief  Polls and waits for a single DMA channel to complete.
 */
EStatus HAL_DMAX_WaitComplete(const EDmaChannel parameCh)
{
    EStatus eStatus     = ERR_STATUS_OK;
    U32     u32ChOffset = 0u;

    u32ChOffset = HAL_DMAX_GetChOffset(parameCh);
    eStatus     = HAL_DMAX_WaitChannel(u32ChOffset);

    return eStatus;
}

/**
 * @brief  Waits for both DMA channels to complete.
 */
EStatus HAL_DMAX_WaitBothComplete(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    /* Wait CH1 first */
    eStatus = HAL_DMAX_WaitChannel(HAL_DMAX_CH1_OFFSET);

    if (D_IS_OK(eStatus))
    {
        /* Then wait CH2 */
        eStatus = HAL_DMAX_WaitChannel(HAL_DMAX_CH2_OFFSET);
    }

    return eStatus;
}

/**
 * @brief  Returns the current status of a DMA channel.
 */
EStatus HAL_DMAX_GetStatus(const EDmaChannel  parameCh,
                                 U32         *parampu32Status)
{
    EStatus eStatus     = ERR_STATUS_OK;
    U32     u32ChOffset = 0u;

    if (parampu32Status == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        u32ChOffset      = HAL_DMAX_GetChOffset(parameCh);
        *parampu32Status = HAL_DMAX_ReadAXIReg(u32ChOffset + HAL_DMAX_REG_STATUS);
    }

    return eStatus;
}

/**
 * @brief  Resets both DMA channels to idle state.
 */
EStatus HAL_DMAX_Reset(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    /* RMW — reset CH1 */
    u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_CTRL);
    D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RESET_BIT);
    HAL_DMAX_WriteAXIReg(HAL_DMAX_CH1_OFFSET + HAL_DMAX_REG_CTRL, u32RegVal);

    /* RMW — reset CH2 */
    u32RegVal = HAL_DMAX_ReadAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_CTRL);
    D_BIT_SET(u32RegVal, HAL_DMAX_CTRL_RESET_BIT);
    HAL_DMAX_WriteAXIReg(HAL_DMAX_CH2_OFFSET + HAL_DMAX_REG_CTRL, u32RegVal);

    gDMAX_bInitialized = D_FALSE;

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Polls a DMA channel until complete or timeout.
 */
static EStatus HAL_DMAX_WaitChannel(const U32 paramu32ChOffset)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32Timeout = HAL_DMAX_TIMEOUT_COUNT;
    U32     u32Status  = 0u;

    u32Status = HAL_DMAX_ReadAXIReg(paramu32ChOffset + HAL_DMAX_REG_STATUS);

    while ((D_BIT_READ(u32Status, HAL_DMAX_STATUS_COMPLETE_BIT) != 1u) &&
           (u32Timeout > 0u))
    {
        u32Timeout--;
        u32Status = HAL_DMAX_ReadAXIReg(paramu32ChOffset + HAL_DMAX_REG_STATUS);
    }

    if (u32Timeout == 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_DMA_TIMEOUT);
    }
    else if (D_BIT_READ(u32Status, HAL_DMAX_STATUS_ERR_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_DMA_ERROR);
    }
    else
    {
        /* Complete — eStatus remains OK */
    }

    return eStatus;
}

/**
 * @brief  Returns the AXI register block offset for a given DMA channel.
 */
static U32 HAL_DMAX_GetChOffset(const EDmaChannel parameCh)
{
    U32 u32Offset = HAL_DMAX_CH1_OFFSET;

    if (parameCh == E_DMA_CH2)
    {
        u32Offset = HAL_DMAX_CH2_OFFSET;
    }

    return u32Offset;
}

/**
 * @brief  Reads a 32-bit value from an AXI-mapped DMA register.
 */
static U32 HAL_DMAX_ReadAXIReg(const U32 paramu32Offset)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(DMA_AXI_BASE_ADDR +
                                               paramu32Offset);
    return *pvu32Reg;
}

/**
 * @brief  Writes a 32-bit value to an AXI-mapped DMA register.
 */
static void HAL_DMAX_WriteAXIReg(const U32 paramu32Offset,
                                 const U32 paramu32Value)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(DMA_AXI_BASE_ADDR +
                                               paramu32Offset);
    *pvu32Reg = paramu32Value;
}