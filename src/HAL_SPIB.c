/**
 ******************************************************************************
 * @file    HAL_SPIB.c
 * @brief   HAL SPI-B — Implementation (PMOD2)
 *
 * @details Implements raw AXI register access to the PL Custom SPI-B
 *          IP core. Identical structure to HAL_SPIA — different base address.
 *          All register accesses use volatile pointers.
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

#include "HAL_SPIB.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief SPI-B control register offset */
#define HAL_SPIB_REG_CTRL               (0x00u)

/** @brief SPI-B status register offset */
#define HAL_SPIB_REG_STATUS             (0x04u)

/** @brief SPI-B data register offset */
#define HAL_SPIB_REG_DATA               (0x08u)

/** @brief SPI-B address register offset */
#define HAL_SPIB_REG_ADDR               (0x0Cu)

/** @brief SPI-B reset register offset */
#define HAL_SPIB_REG_RESET              (0x10u)

/** @brief SPI-B status register — busy bit position */
#define HAL_SPIB_STATUS_BUSY_BIT        (0u)

/** @brief SPI-B status register — error bit position */
#define HAL_SPIB_STATUS_ERR_BIT         (1u)

/** @brief SPI-B control register — enable bit position */
#define HAL_SPIB_CTRL_EN_BIT            (0u)

/** @brief SPI-B reset value */
#define HAL_SPIB_RESET_VAL              (0x00000001u)

/** @brief SPI-B busy poll timeout count */
#define HAL_SPIB_BUSY_TIMEOUT_COUNT     (10000u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gSPIB_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_SPIB_WaitReady(void);
static U32     HAL_SPIB_ReadAXIReg(const U32 paramu32Offset);
static void    HAL_SPIB_WriteAXIReg(const U32 paramu32Offset,
                                    const U32 paramu32Value);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the SPI-B AXI interface.
 */
EStatus HAL_SPIB_Init(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gSPIB_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        /* Reset SPI-B IP to known state */
        HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_RESET, HAL_SPIB_RESET_VAL);

        /* RMW — enable SPI-B */
        u32RegVal = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_SPIB_CTRL_EN_BIT);
        HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_CTRL, u32RegVal);

        /* Verify enable bit is set */
        u32RegVal = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_CTRL);

        if (D_BIT_READ(u32RegVal, HAL_SPIB_CTRL_EN_BIT) != 1u)
        {
            eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
        }
        else
        {
            gSPIB_bInitialized = D_TRUE;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from the PL Custom SPI-B IP via AXI.
 */
EStatus HAL_SPIB_ReadReg(const U8   paramu8RegAddr,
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
    else if (gSPIB_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIB_WaitReady();

        if (D_IS_OK(eStatus))
        {
            HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_ADDR, (U32)paramu8RegAddr);
            eStatus = HAL_SPIB_WaitReady();

            if (D_IS_OK(eStatus))
            {
                *parampu32Data = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_DATA);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to the PL Custom SPI-B IP via AXI.
 */
EStatus HAL_SPIB_WriteReg(const U8  paramu8RegAddr,
                          const U32 paramu32Data)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (paramu8RegAddr > SPI_MAX_REG_ADDR)
    {
        eStatus = D_ERR_HAL(ERR_HAL_INVALID_REG);
    }
    else if (gSPIB_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_SPIB_WaitReady();

        if (D_IS_OK(eStatus))
        {
            HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_ADDR, (U32)paramu8RegAddr);
            HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_DATA, paramu32Data);
            eStatus = HAL_SPIB_WaitReady();
        }
    }

    return eStatus;
}

/**
 * @brief  Reads the SPI-B IP status register.
 */
EStatus HAL_SPIB_GetStatus(U32 *parampu32Status)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Status == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        *parampu32Status = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_STATUS);
    }

    return eStatus;
}

/**
 * @brief  Resets the SPI-B IP core to its default state.
 */
EStatus HAL_SPIB_Reset(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    HAL_SPIB_WriteAXIReg(HAL_SPIB_REG_RESET, HAL_SPIB_RESET_VAL);

    u32RegVal = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_CTRL);

    if (D_BIT_READ(u32RegVal, HAL_SPIB_CTRL_EN_BIT) != 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
    }
    else
    {
        gSPIB_bInitialized = D_FALSE;
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Polls the SPI-B status register until ready or timeout.
 */
static EStatus HAL_SPIB_WaitReady(void)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32Timeout = HAL_SPIB_BUSY_TIMEOUT_COUNT;
    U32     u32Status  = 0u;

    u32Status = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_STATUS);

    while ((D_BIT_READ(u32Status, HAL_SPIB_STATUS_BUSY_BIT) == 1u) &&
           (u32Timeout > 0u))
    {
        u32Timeout--;
        u32Status = HAL_SPIB_ReadAXIReg(HAL_SPIB_REG_STATUS);
    }

    if (u32Timeout == 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_SPI_TIMEOUT);
    }
    else if (D_BIT_READ(u32Status, HAL_SPIB_STATUS_ERR_BIT) == 1u)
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
 */
static U32 HAL_SPIB_ReadAXIReg(const U32 paramu32Offset)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(SPI_B_AXI_BASE_ADDR +
                                               paramu32Offset);
    return *pvu32Reg;
}

/**
 * @brief  Writes a 32-bit value to an AXI-mapped register.
 */
static void HAL_SPIB_WriteAXIReg(const U32 paramu32Offset,
                                 const U32 paramu32Value)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(SPI_B_AXI_BASE_ADDR +
                                               paramu32Offset);
    *pvu32Reg = paramu32Value;
}