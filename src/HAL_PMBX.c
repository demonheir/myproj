/**
 ******************************************************************************
 * @file    HAL_PMBX.c
 * @brief   HAL PMBus — Implementation (PMOD4)
 *
 * @details Implements raw AXI register access to the PL Custom PMBus IP.
 *          PMBus transaction: write device address + command code + data
 *          to AXI registers, trigger transfer, poll for complete.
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

#include "HAL_PMBX.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief PMBus control register offset */
#define HAL_PMBX_REG_CTRL               (0x00u)

/** @brief PMBus status register offset */
#define HAL_PMBX_REG_STATUS             (0x04u)

/** @brief PMBus device address register offset */
#define HAL_PMBX_REG_DEV_ADDR           (0x08u)

/** @brief PMBus command code register offset */
#define HAL_PMBX_REG_CMD_CODE           (0x0Cu)

/** @brief PMBus write data register offset */
#define HAL_PMBX_REG_WR_DATA            (0x10u)

/** @brief PMBus read data register offset */
#define HAL_PMBX_REG_RD_DATA            (0x14u)

/** @brief PMBus reset register offset */
#define HAL_PMBX_REG_RESET              (0x18u)

/** @brief PMBus control — enable bit */
#define HAL_PMBX_CTRL_EN_BIT            (0u)

/** @brief PMBus control — read/write select bit (1=Read, 0=Write) */
#define HAL_PMBX_CTRL_RW_BIT            (1u)

/** @brief PMBus control — transfer start bit */
#define HAL_PMBX_CTRL_START_BIT         (2u)

/** @brief PMBus status — busy bit */
#define HAL_PMBX_STATUS_BUSY_BIT        (0u)

/** @brief PMBus status — NACK bit */
#define HAL_PMBX_STATUS_NACK_BIT        (1u)

/** @brief PMBus status — fault bit */
#define HAL_PMBX_STATUS_FAULT_BIT       (2u)

/** @brief PMBus status — error bit */
#define HAL_PMBX_STATUS_ERR_BIT         (3u)

/** @brief PMBus reset value */
#define HAL_PMBX_RESET_VAL              (0x00000001u)

/** @brief PMBus busy poll timeout count */
#define HAL_PMBX_BUSY_TIMEOUT_COUNT     (10000u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gPMBX_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus HAL_PMBX_WaitReady(void);
static U32     HAL_PMBX_ReadAXIReg(const U32 paramu32Offset);
static void    HAL_PMBX_WriteAXIReg(const U32 paramu32Offset,
                                    const U32 paramu32Value);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the PMBus AXI interface.
 */
EStatus HAL_PMBX_Init(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gPMBX_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_HAL(ERR_HAL_OK);
    }
    else
    {
        /* Reset PMBus IP to known state */
        HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_RESET, HAL_PMBX_RESET_VAL);

        /* RMW — enable PMBus IP */
        u32RegVal = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_CTRL);
        D_BIT_SET(u32RegVal, HAL_PMBX_CTRL_EN_BIT);
        HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_CTRL, u32RegVal);

        /* Verify enable bit set */
        u32RegVal = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_CTRL);

        if (D_BIT_READ(u32RegVal, HAL_PMBX_CTRL_EN_BIT) != 1u)
        {
            eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
        }
        else
        {
            gPMBX_bInitialized = D_TRUE;
        }
    }

    return eStatus;
}

/**
 * @brief  Reads a register from PMBus device via PL Custom PMBus IP.
 */
EStatus HAL_PMBX_ReadReg(const U8  paramu8DevAddr,
                         const U8  paramu8CmdCode,
                               U8 *parampu8Data)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (parampu8Data == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (gPMBX_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_PMBX_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Load device address and command code */
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_DEV_ADDR, (U32)paramu8DevAddr);
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_CMD_CODE, (U32)paramu8CmdCode);

            /* RMW — set READ bit and trigger start */
            u32RegVal = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_CTRL);
            D_BIT_SET(u32RegVal, HAL_PMBX_CTRL_RW_BIT);
            D_BIT_SET(u32RegVal, HAL_PMBX_CTRL_START_BIT);
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_CTRL, u32RegVal);

            /* Wait for transfer complete */
            eStatus = HAL_PMBX_WaitReady();

            if (D_IS_OK(eStatus))
            {
                *parampu8Data = (U8)(HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_RD_DATA)
                                     & 0xFFu);
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Writes a register to PMBus device via PL Custom PMBus IP.
 */
EStatus HAL_PMBX_WriteReg(const U8 paramu8DevAddr,
                          const U8 paramu8CmdCode,
                          const U8 paramu8Data)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    if (gPMBX_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_HAL(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        eStatus = HAL_PMBX_WaitReady();

        if (D_IS_OK(eStatus))
        {
            /* Load device address, command code and data */
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_DEV_ADDR, (U32)paramu8DevAddr);
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_CMD_CODE, (U32)paramu8CmdCode);
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_WR_DATA,  (U32)paramu8Data);

            /* RMW — clear READ bit and trigger start */
            u32RegVal = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_CTRL);
            D_BIT_CLR(u32RegVal, HAL_PMBX_CTRL_RW_BIT);
            D_BIT_SET(u32RegVal, HAL_PMBX_CTRL_START_BIT);
            HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_CTRL, u32RegVal);

            /* Wait for transfer complete */
            eStatus = HAL_PMBX_WaitReady();
        }
    }

    return eStatus;
}

/**
 * @brief  Reads the PMBus IP status register.
 */
EStatus HAL_PMBX_GetStatus(U32 *parampu32Status)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampu32Status == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        *parampu32Status = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_STATUS);
    }

    return eStatus;
}

/**
 * @brief  Resets the PMBus IP core to its default state.
 */
EStatus HAL_PMBX_Reset(void)
{
    EStatus eStatus   = ERR_STATUS_OK;
    U32     u32RegVal = 0u;

    HAL_PMBX_WriteAXIReg(HAL_PMBX_REG_RESET, HAL_PMBX_RESET_VAL);

    u32RegVal = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_CTRL);

    if (D_BIT_READ(u32RegVal, HAL_PMBX_CTRL_EN_BIT) != 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_AXI_ERROR);
    }
    else
    {
        gPMBX_bInitialized = D_FALSE;
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Polls PMBus status until ready or timeout.
 *         Checks for NACK, fault and error conditions.
 */
static EStatus HAL_PMBX_WaitReady(void)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U32     u32Timeout = HAL_PMBX_BUSY_TIMEOUT_COUNT;
    U32     u32Status  = 0u;

    u32Status = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_STATUS);

    while ((D_BIT_READ(u32Status, HAL_PMBX_STATUS_BUSY_BIT) == 1u) &&
           (u32Timeout > 0u))
    {
        u32Timeout--;
        u32Status = HAL_PMBX_ReadAXIReg(HAL_PMBX_REG_STATUS);
    }

    if (u32Timeout == 0u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_PMBUS_TIMEOUT);
    }
    else if (D_BIT_READ(u32Status, HAL_PMBX_STATUS_NACK_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_PMBUS_NACK);
    }
    else if (D_BIT_READ(u32Status, HAL_PMBX_STATUS_FAULT_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_PMBUS_ERROR);
    }
    else if (D_BIT_READ(u32Status, HAL_PMBX_STATUS_ERR_BIT) == 1u)
    {
        eStatus = D_ERR_HAL(ERR_HAL_PMBUS_ERROR);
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
static U32 HAL_PMBX_ReadAXIReg(const U32 paramu32Offset)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(PMBUS_AXI_BASE_ADDR +
                                               paramu32Offset);
    return *pvu32Reg;
}

/**
 * @brief  Writes a 32-bit value to an AXI-mapped register.
 */
static void HAL_PMBX_WriteAXIReg(const U32 paramu32Offset,
                                 const U32 paramu32Value)
{
    volatile U32 *pvu32Reg = (volatile U32 *)(PMBUS_AXI_BASE_ADDR +
                                               paramu32Offset);
    *pvu32Reg = paramu32Value;
}