/**
 ******************************************************************************
 * @file    SVC_PRPH.c
 * @brief   SVC Peripheral Service — Implementation
 *
 * @details Implements peripheral read/write service functions.
 *          Each function validates parameters, calls the correct HAL
 *          function and translates HAL error codes to Driver layer
 *          error codes using D_ERR_DRV() propagation macro.
 *
 * @note    No extern variables. All module state is static.
 *          No AXI access. No packet handling. No LWIP. No FreeRTOS.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "SVC_PRPH.h"

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gPRPH_bInitialized = D_FALSE;

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes all peripheral HAL modules.
 */
EStatus SVC_PRPH_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gPRPH_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_ALREADY_INITIALIZED);
    }
    else
    {
        /* Initialize SPI-A */
        eStatus = HAL_SPIA_Init();

        if (D_IS_OK(eStatus))
        {
            /* Initialize SPI-B */
            eStatus = HAL_SPIB_Init();
        }

        if (D_IS_OK(eStatus))
        {
            /* Initialize I2C */
            eStatus = HAL_I2CC_Init();
        }

        if (D_IS_OK(eStatus))
        {
            /* Initialize PMBus */
            eStatus = HAL_PMBX_Init();
        }

        if (D_IS_OK(eStatus))
        {
            gPRPH_bInitialized = D_TRUE;
        }
        else
        {
            eStatus = D_ERR_DRV(ERR_DRV_INIT_FAIL);
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the SPI-A peripheral (PMOD1).
 */
EStatus SVC_PRPH_SPIARead(const U8   paramu8RegAddr,
                                U32 *parampu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Data == D_NULL)
    {
        eStatus = D_ERR_DRV(EPRJ_NULL_PTR);
    }
    else if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIA_ReadReg(paramu8RegAddr, parampu32Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_READ_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the SPI-A peripheral (PMOD1).
 */
EStatus SVC_PRPH_SPIAWrite(const U8  paramu8RegAddr,
                           const U32 paramu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIA_WriteReg(paramu8RegAddr, paramu32Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_WRITE_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the SPI-B peripheral (PMOD2).
 */
EStatus SVC_PRPH_SPIBRead(const U8   paramu8RegAddr,
                                U32 *parampu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Data == D_NULL)
    {
        eStatus = D_ERR_DRV(EPRJ_NULL_PTR);
    }
    else if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIB_ReadReg(paramu8RegAddr, parampu32Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_READ_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the SPI-B peripheral (PMOD2).
 */
EStatus SVC_PRPH_SPIBWrite(const U8  paramu8RegAddr,
                           const U32 paramu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIB_WriteReg(paramu8RegAddr, paramu32Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_WRITE_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the I2C peripheral (PMOD3).
 */
EStatus SVC_PRPH_I2CRead(const U8  paramu8DevAddr,
                         const U8  paramu8RegAddr,
                               U8 *parampu8Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_DRV(EPRJ_NULL_PTR);
    }
    else if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_I2CC_ReadReg(paramu8DevAddr,
                                   paramu8RegAddr,
                                   parampu8Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_READ_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the I2C peripheral (PMOD3).
 */
EStatus SVC_PRPH_I2CWrite(const U8 paramu8DevAddr,
                          const U8 paramu8RegAddr,
                          const U8 paramu8Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_I2CC_WriteReg(paramu8DevAddr,
                                    paramu8RegAddr,
                                    paramu8Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_WRITE_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the PMBus peripheral (PMOD4).
 */
EStatus SVC_PRPH_PMBusRead(const U8  paramu8DevAddr,
                           const U8  paramu8CmdCode,
                                 U8 *parampu8Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_DRV(EPRJ_NULL_PTR);
    }
    else if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_PMBX_ReadReg(paramu8DevAddr,
                                   paramu8CmdCode,
                                   parampu8Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_READ_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the PMBus peripheral (PMOD4).
 */
EStatus SVC_PRPH_PMBusWrite(const U8 paramu8DevAddr,
                            const U8 paramu8CmdCode,
                            const U8 paramu8Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gPRPH_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_DRV(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_PMBX_WriteReg(paramu8DevAddr,
                                    paramu8CmdCode,
                                    paramu8Data);

        if (D_IS_ERR(eStatus))
        {
            eStatus = D_ERR_DRV(ERR_DRV_WRITE_FAIL) | eStatus;
        }
    }

    return eStatus;
}

/**
 * @brief  Resets all peripheral HAL modules to default state.
 */
EStatus SVC_PRPH_Reset(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    eStatus = HAL_SPIA_Reset();

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_SPIB_Reset();
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_I2CC_Reset();
    }

    if (D_IS_OK(eStatus))
    {
        eStatus = HAL_PMBX_Reset();
    }

    if (D_IS_OK(eStatus))
    {
        gPRPH_bInitialized = D_FALSE;
    }

    return eStatus;
}