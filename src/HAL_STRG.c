/**
 ******************************************************************************
 * @file    HAL_STRG.c
 * @brief   HAL Storage — Implementation (eMMC + DDR4)
 *
 * @details Implements FW binary staging to eMMC or DDR4.
 *          Storage target decided at first Write call based on FW size.
 *          Decision is locked for entire transfer session.
 *          eMMC: uses platform BSP write API.
 *          DDR4: direct memory copy to staging base address.
 *
 * @note    No extern variables. All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *          No dynamic memory (Coding Standard 7.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "HAL_STRG.h"

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

/** @brief Storage module initialization flag */
static BOOL           gSTRG_bInitialized  = D_FALSE;

/** @brief Currently active storage target — decided at first Write */
static EStorageTarget gSTRG_eActiveTarget = E_STORAGE_EMMC;

/** @brief Target decision locked flag — prevents mid-transfer change */
static BOOL           gSTRG_bTargetLocked = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_STRG_DecideTarget(const U32 paramu32TotalFWSize);
static EStatus HAL_STRG_ValidateOffset(const U32 paramu32Offset,
                                       const U32 paramu32Len);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the storage subsystem.
 */
EStatus HAL_STRG_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gSTRG_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        gSTRG_eActiveTarget = E_STORAGE_EMMC;
        gSTRG_bTargetLocked = D_FALSE;
        gSTRG_bInitialized  = D_TRUE;
    }

    return eStatus;
}

/**
 * @brief  Decides target and writes FW chunk to selected storage.
 */
EStatus HAL_STRG_Write(const U32  paramu32TotalFWSize,
                       const U32  paramu32Offset,
                             U8  *parampu8Data,
                       const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (gSTRG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /* Decide and lock target on first write of a session */
        if (gSTRG_bTargetLocked != D_TRUE)
        {
            eStatus = HAL_STRG_DecideTarget(paramu32TotalFWSize);

            if (D_IS_OK(eStatus))
            {
                gSTRG_bTargetLocked = D_TRUE;
            }
        }

        if (D_IS_OK(eStatus))
        {
            eStatus = HAL_STRG_ValidateOffset(paramu32Offset, paramu32Len);
        }

        if (D_IS_OK(eStatus))
        {
            if (gSTRG_eActiveTarget == E_STORAGE_EMMC)
            {
                eStatus = HAL_STRG_EMMCWrite(EMMC_FW_STAGE_OFFSET +
                                             paramu32Offset,
                                             parampu8Data,
                                             paramu32Len);
            }
            else
            {
                eStatus = HAL_STRG_DDR4Write(paramu32Offset,
                                             parampu8Data,
                                             paramu32Len);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Reads data from the active staging area.
 */
EStatus HAL_STRG_Read(const U32  paramu32Offset,
                            U8  *parampu8Data,
                      const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;
    U8     *pu8Src  = D_NULL;
    U32     u32Idx  = 0u;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (gSTRG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_STRG_ValidateOffset(paramu32Offset, paramu32Len);

        if (D_IS_OK(eStatus))
        {
            if (gSTRG_eActiveTarget == E_STORAGE_DDR4)
            {
                /* DDR4 — direct memory read from staging base */
                pu8Src = (U8 *)(DDR4_FW_STAGE_BASE_ADDR + paramu32Offset);

                for (u32Idx = 0u; u32Idx < paramu32Len; u32Idx++)
                {
                    parampu8Data[u32Idx] = pu8Src[u32Idx];
                }
            }
            else
            {
                /*
                 * eMMC read — BSP API placeholder.
                 * Replace with actual BSP eMMC read call during integration.
                 * eStatus = BSP_eMMC_Read(EMMC_FW_STAGE_OFFSET + paramu32Offset,
                 *                         parampu8Data, paramu32Len);
                 */
                D_UNUSED(pu8Src);
                D_UNUSED(u32Idx);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Returns which storage target is currently active.
 */
EStatus HAL_STRG_GetTarget(EStorageTarget *parampeTarget)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampeTarget == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (gSTRG_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        *parampeTarget = gSTRG_eActiveTarget;
    }

    return eStatus;
}

/**
 * @brief  Writes data directly to eMMC at specified offset.
 */
EStatus HAL_STRG_EMMCWrite(const U32  paramu32Offset,
                                 U8  *parampu8Data,
                           const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu32Len == 0u)
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /*
         * eMMC write — BSP API placeholder.
         * Replace with actual BSP/XilFFS or SD/eMMC driver write call.
         * eStatus = BSP_eMMC_Write(paramu32Offset, parampu8Data, paramu32Len);
         */
        D_UNUSED(paramu32Offset);
        D_UNUSED(parampu8Data);
        D_UNUSED(paramu32Len);
    }

    return eStatus;
}

/**
 * @brief  Writes data directly to DDR4 staging area.
 */
EStatus HAL_STRG_DDR4Write(const U32  paramu32Offset,
                                 U8  *parampu8Data,
                           const U32  paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;
    U8     *pu8Dst  = D_NULL;
    U32     u32Idx  = 0u;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu32Len == 0u)
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /* Direct memory write to DDR4 staging region */
        pu8Dst = (U8 *)(DDR4_FW_STAGE_BASE_ADDR + paramu32Offset);

        for (u32Idx = 0u; u32Idx < paramu32Len; u32Idx++)
        {
            pu8Dst[u32Idx] = parampu8Data[u32Idx];
        }
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Decides storage target based on total FW size.
 *         FW size <= D_STORAGE_DDR4_THRESHOLD → DDR4
 *         FW size >  D_STORAGE_DDR4_THRESHOLD → eMMC
 */
static EStatus HAL_STRG_DecideTarget(const U32 paramu32TotalFWSize)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((paramu32TotalFWSize == 0u) ||
        (paramu32TotalFWSize > D_MAX_FW_SIZE))
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        if (paramu32TotalFWSize <= D_STORAGE_DDR4_THRESHOLD)
        {
            gSTRG_eActiveTarget = E_STORAGE_DDR4;
        }
        else
        {
            gSTRG_eActiveTarget = E_STORAGE_EMMC;
        }
    }

    return eStatus;
}

/**
 * @brief  Validates that offset + length does not exceed staging area size.
 */
static EStatus HAL_STRG_ValidateOffset(const U32 paramu32Offset,
                                       const U32 paramu32Len)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32EndAddr = 0u;

    /* Check for overflow before adding */
    if (paramu32Len > (D_MAX_FW_SIZE - paramu32Offset))
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        u32EndAddr = paramu32Offset + paramu32Len;

        if (u32EndAddr > D_MAX_FW_SIZE)
        {
            eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
        }
    }

    return eStatus;
}