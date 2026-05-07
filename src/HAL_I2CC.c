/**
 ******************************************************************************
 * @file    HAL_I2CC.c
 * @brief   HAL I2C — Implementation (PMOD3)
 *
 * @details Implements raw AXI register access to the PL Custom I2C IP.
 *          I2C transaction: write device address + reg address + data
 *          to AXI registers, then trigger transfer and poll for complete.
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

#include "HAL_I2CC.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief I2C control register offset */
#define HAL_I2CC_REG_CTRL               (0x00u)

/** @brief I2C status register offset */
#define HAL_I2CC_REG_STATUS             (0x04u)

/** @brief I2C device address register offset */
#define HAL_I2CC_REG_DEV_ADDR           (0x08u)

/** @brief I2C register address offset */
#define HAL_I2CC_REG_REG_ADDR           (0x0Cu)

/** @brief I2C write data register offset */
#define HAL_I2CC_REG_WR_DATA            (0x10u)

/** @brief I2C read data register offset */
#define HAL_I2CC_REG_RD_DATA            (0x14u)

/** @brief I2C reset register offset */
#define HAL_I2CC_REG_RESET              (0x18u)

/** @brief I2C control — enable bit */
#define HAL_I2CC_CTRL_EN_BIT            (0u)

/** @brief I2C control — read/write select bit (1=Read, 0=Write) */
#define HAL_I2CC_CTRL_RW_BIT            (1u)

/** @brief I2C control — transfer start bit */
#define HAL_I2CC_CTRL_START_BIT         (2u)

/** @brief I2C status — busy bit */
#define HAL_I2CC_STATUS_BUSY_BIT        (0u)

/** @brief I2C status — NACK bit */
#define HAL_I2CC_STATUS_NACK_BIT        (1u)

/** @brief I2C status — error bit */
#define HAL_I2CC_STATUS_ERR_BIT         (2u)

/** @brief I2C reset value */
#define HAL_I2CC_RESET_VAL              (0x00000001u)

/** @brief I2C busy poll timeout count */
#define HAL_I2CC_BUSY_TIMEOUT_COUNT     (10000u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gI2CC_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_I2CC_WaitReady(void);
static U32     HAL_I2CC_ReadAXIReg(const U32 paramu32Offset);
static void    HAL_I2CC_WriteAXIReg(const U32 paramu32Offset,
                                    const U32 paramu32Value);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the I2C AXI interface.
 */
EStatus HAL_I2CC_Init(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gI2CC_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        /* Reset I2C IP to known state */
        HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_RESET, HAL_I2CC_RESET_VAL);

        /* RMW — enable I2C IP */
        u32RegVal = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_I2CC_CTRL_EN_BIT);
        HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_CTRL, u32RegVal);

        /* Verify enable bit set */
        u32RegVal = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_CTRL);

        if (D_BIT_READ(u32RegVal, HAL_I2CC_CTRL_EN_BIT) != 1u)
        {
            eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
        }
        else
        {
            gI2CC_bInitialized = D_TRUE;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from an I2C device via PL Custom I2C IP.
 */
EStatus HAL_I2CC_ReadReg(const U8  paramu8DevAddr,
                         const U8  paramu8RegAddr,
                               U8 *parampu8Data)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (gI2CC_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_I2CC_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Load device address and register address */
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_DEV_ADDR, (U32)paramu8DevAddr);
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_REG_ADDR, (U32)paramu8RegAddr);

            /* RMW control register — set READ bit, trigger start */
            u32RegVal = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_CTRL);
            D_BIT_SET(u32RegVal, HAL_I2CC_CTRL_RW_BIT);
            D_BIT_SET(u32RegVal, HAL_I2CC_CTRL_START_BIT);
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_CTRL, u32RegVal);

            /* Wait for transfer complete */
            eStatus = HAL_I2CC_WaitReady();

            if (D_IS_OK(eStatus))
            {
                /* Read data from I2C read data register */
                *parampu8Data = (U8)(HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_RD_DATA)
                                     & 0xFFu);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to an I2C device via PL Custom I2C IP.
 */
EStatus HAL_I2CC_WriteReg(const U8 paramu8DevAddr,
                          const U8 paramu8RegAddr,
                          const U8 paramu8Data)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gI2CC_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_I2CC_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Load device address, register address and data */
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_DEV_ADDR, (U32)paramu8DevAddr);
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_REG_ADDR, (U32)paramu8RegAddr);
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_WR_DATA,  (U32)paramu8Data);

            /* RMW control register — clear READ bit, trigger start */
            u32RegVal = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_CTRL);
            D_BIT_CLR(u32RegVal, HAL_I2CC_CTRL_RW_BIT);
            D_BIT_SET(u32RegVal, HAL_I2CC_CTRL_START_BIT);
            HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_CTRL, u32RegVal);

            /* Wait for transfer complete */
            eStatus = HAL_I2CC_WaitReady();
        }
    }

    return eStatus;
}

/**
 * @brief  Reads the I2C IP status register.
 */
EStatus HAL_I2CC_GetStatus(U32 *parampu32Status)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Status == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        *parampu32Status = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_STATUS);
    }

    return eStatus;
}

/**
 * @brief  Resets the I2C IP core to its default state.
 */
EStatus HAL_I2CC_Reset(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    HAL_I2CC_WriteAXIReg(HAL_I2CC_REG_RESET, HAL_I2CC_RESET_VAL);

    u32RegVal = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_CTRL);

    if (D_BIT_READ(u32RegVal, HAL_I2CC_CTRL_EN_BIT) != 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
    }
    else
    {
        gI2CC_bInitialized = D_FALSE;
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Polls I2C status until ready or timeout.
 *         Also checks for NACK and error conditions.
 */
static EStatus HAL_I2CC_WaitReady(void)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32Timeout = HAL_I2CC_BUSY_TIMEOUT_COUNT;
    U32     u32Status  = 0u;

    u32Status = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_STATUS);

    while ((D_BIT_READ(u32Status, HAL_I2CC_STATUS_BUSY_BIT) == 1u) &&
           (u32Timeout > 0u))
    {
        u32Timeout--;
        u32Status = HAL_I2CC_ReadAXIReg(HAL_I2CC_REG_STATUS);
    }

    if (u32Timeout == 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_I2C_TIMEOUT);
    }
    else if (D_BIT_READ(u32Status, HAL_I2CC_STATUS_NACK_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_I2C_NACK);
    }
    else if (D_BIT_READ(u32Status, HAL_I2CC_STATUS_ERR_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_I2C_ERROR);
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
static U32 HAL_I2CC_ReadAXIReg(const U32 paramu32Offset)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(I2C_AXI_BASE_ADDR +
                                               paramu32Offset);
    return *pvu32Reg;
}

/**
 * @brief  Writes a 32-bit value to an AXI-mapped register.
 */
static void HAL_I2CC_WriteAXIReg(const U32 paramu32Offset,
                                 const U32 paramu32Value)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(I2C_AXI_BASE_ADDR +
                                               paramu32Offset);
    *pvu32Reg = paramu32Value;
}