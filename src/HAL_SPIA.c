/**
 ******************************************************************************
 * @file    HAL_SPIA.c
 * @brief   HAL SPI-A — Implementation (PMOD1)
 *
 * @details Implements raw AXI register access to the PL Custom SPI-A
 *          IP core. All register accesses use volatile pointers.
 *          Read-Modify-Write discipline enforced for all bit operations.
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

#include "HAL_SPIA.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief SPI-A control register offset */
#define HAL_SPIA_REG_CTRL               (0x00u)

/** @brief SPI-A status register offset */
#define HAL_SPIA_REG_STATUS             (0x04u)

/** @brief SPI-A data register offset */
#define HAL_SPIA_REG_DATA               (0x08u)

/** @brief SPI-A address register offset */
#define HAL_SPIA_REG_ADDR               (0x0Cu)

/** @brief SPI-A reset register offset */
#define HAL_SPIA_REG_RESET              (0x10u)

/** @brief SPI-A status register — busy bit position */
#define HAL_SPIA_STATUS_BUSY_BIT        (0u)

/** @brief SPI-A status register — error bit position */
#define HAL_SPIA_STATUS_ERR_BIT         (1u)

/** @brief SPI-A control register — enable bit position */
#define HAL_SPIA_CTRL_EN_BIT            (0u)

/** @brief SPI-A reset value — resets IP to known state */
#define HAL_SPIA_RESET_VAL              (0x00000001u)

/** @brief SPI-A busy poll timeout count */
#define HAL_SPIA_BUSY_TIMEOUT_COUNT     (10000u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gSPIA_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_SPIA_WaitReady(void);
static U32     HAL_SPIA_ReadAXIReg(const U32 paramu32Offset);
static void    HAL_SPIA_WriteAXIReg(const U32 paramu32Offset,
                                    const U32 paramu32Value);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the SPI-A AXI interface.
 */
EStatus HAL_SPIA_Init(void)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32RegVal  = 0u;

    if (gSPIA_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        /* Reset SPI-A IP to known state */
        HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_RESET, HAL_SPIA_RESET_VAL);

        /* Read back control register — RMW to enable SPI-A */
        u32RegVal = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_SPIA_CTRL_EN_BIT);
        HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_CTRL, u32RegVal);

        /* Verify enable bit is set */
        u32RegVal = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_CTRL);

        if (D_BIT_READ(u32RegVal, HAL_SPIA_CTRL_EN_BIT) != 1u)
        {
            eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
        }
        else
        {
            gSPIA_bInitialized = D_TRUE;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the PL Custom SPI-A IP via AXI.
 */
EStatus HAL_SPIA_ReadReg(const U8   paramu8RegAddr,
                               U32 *parampu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu8RegAddr > SPI_MAX_REG_ADDR)
    {
        eStatus = D_ERR_HAL(ERR_HAL_INVALID_REG);
    }
    else if (gSPIA_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /* Wait for SPI-A IP to be ready */
        eStatus = HAL_SPIA_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Write target register address to AXI address register */
            HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_ADDR, (U32)paramu8RegAddr);

            /* Wait for read to complete */
            eStatus = HAL_SPIA_WaitReady();

            if (D_IS_OK(eStatus))
            {
                /* Read data from AXI data register */
                *parampu32Data = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_DATA);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the PL Custom SPI-A IP via AXI.
 */
EStatus HAL_SPIA_WriteReg(const U8  paramu8RegAddr,
                          const U32 paramu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (paramu8RegAddr > SPI_MAX_REG_ADDR)
    {
        eStatus = D_ERR_HAL(ERR_HAL_INVALID_REG);
    }
    else if (gSPIA_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /* Wait for SPI-A IP to be ready */
        eStatus = HAL_SPIA_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Write target register address */
            HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_ADDR, (U32)paramu8RegAddr);

            /* Write data to AXI data register */
            HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_DATA, paramu32Data);

            /* Wait for write to complete */
            eStatus = HAL_SPIA_WaitReady();
        }
    }

    return eStatus;
}

/**
 * @brief  Reads the SPI-A IP status register.
 */
EStatus HAL_SPIA_GetStatus(U32 *parampu32Status)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Status == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        *parampu32Status = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_STATUS);
    }

    return eStatus;
}

/**
 * @brief  Resets the SPI-A IP core to its default state.
 */
EStatus HAL_SPIA_Reset(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    /* Write reset value to reset register */
    HAL_SPIA_WriteAXIReg(HAL_SPIA_REG_RESET, HAL_SPIA_RESET_VAL);

    /* Verify reset completed — control register should read default */
    u32RegVal = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_CTRL);

    if (D_BIT_READ(u32RegVal, HAL_SPIA_CTRL_EN_BIT) != 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
    }
    else
    {
        gSPIA_bInitialized = D_FALSE;
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Polls the SPI-A status register until ready or timeout.
 */
static EStatus HAL_SPIA_WaitReady(void)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32Timeout = HAL_SPIA_BUSY_TIMEOUT_COUNT;
    U32     u32Status  = 0u;

    u32Status = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_STATUS);

    while ((D_BIT_READ(u32Status, HAL_SPIA_STATUS_BUSY_BIT) == 1u) &&
           (u32Timeout > 0u))
    {
        u32Timeout--;
        u32Status = HAL_SPIA_ReadAXIReg(HAL_SPIA_REG_STATUS);
    }

    if (u32Timeout == 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_SPI_TIMEOUT);
    }
    else if (D_BIT_READ(u32Status, HAL_SPIA_STATUS_ERR_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_SPI_ERROR);
    }
    else
    {
        /* Ready — eStatus remains OK */
    }

    return eStatus;
}

/**
 * @brief  Reads a 32-bit value from an AXI-mapped register.
 *         Uses volatile pointer — prevents compiler optimization.
 */
static U32 HAL_SPIA_ReadAXIReg(const U32 paramu32Offset)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(SPI_A_AXI_BASE_ADDR +
                                               paramu32Offset);
    return *pvu32Reg;
}

/**
 * @brief  Writes a 32-bit value to an AXI-mapped register.
 *         Uses volatile pointer — prevents compiler optimization.
 */
static void HAL_SPIA_WriteAXIReg(const U32 paramu32Offset,
                                 const U32 paramu32Value)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(SPI_A_AXI_BASE_ADDR +
                                               paramu32Offset);
    *pvu32Reg = paramu32Value;
}