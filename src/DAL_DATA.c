/**
 ******************************************************************************
 * @file    DAL_DATA.c
 * @brief   DAL Data Handler — Implementation
 *
 * @details Implements payload extraction from AyarPacket_t and
 *          response payload construction for all operation types.
 *
 *          Register Op Payload Layout (Write):
 *          [0] DevAddr   [1] RegAddr   [2-5] Data (big endian)
 *
 *          Register Op Payload Layout (Read):
 *          [0] DevAddr   [1] RegAddr
 *
 *          FW Chunk Payload Layout:
 *          [0-3] TotalFWSize   [4-7] ChunkOffset   [8-N] ChunkData
 *
 *          FW Prog Payload Layout:
 *          [0] FlashTarget
 *
 *          Register Read Response Payload:
 *          [0] RegAddr   [1-4] ReadData (big endian)
 *
 * @note    No extern variables. All module state is static.
 *          No HW access. No FreeRTOS. No LWIP.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "DAL_DATA.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Register op payload — device address byte index */
#define DAL_DATA_REG_IDX_DEV_ADDR       (0u)

/** @brief Register op payload — register address byte index */
#define DAL_DATA_REG_IDX_REG_ADDR       (1u)

/** @brief Register op payload — data start byte index */
#define DAL_DATA_REG_IDX_DATA           (2u)

/** @brief Minimum payload size for read op (DevAddr + RegAddr) */
#define DAL_DATA_REG_READ_PAYLOAD_MIN   (2u)

/** @brief Minimum payload size for write op (DevAddr + RegAddr + Data) */
#define DAL_DATA_REG_WRITE_PAYLOAD_MIN  (6u)

/** @brief FW chunk payload — total FW size field start index */
#define DAL_DATA_FW_IDX_TOTAL_SIZE      (0u)

/** @brief FW chunk payload — chunk offset field start index */
#define DAL_DATA_FW_IDX_CHUNK_OFFSET    (4u)

/** @brief FW chunk payload — chunk data start index */
#define DAL_DATA_FW_IDX_CHUNK_DATA      (8u)

/** @brief Minimum FW chunk payload header size */
#define DAL_DATA_FW_CHUNK_HDR_SIZE      (8u)

/** @brief FW program payload — flash target byte index */
#define DAL_DATA_FWPROG_IDX_TARGET      (0u)

/** @brief Minimum FW program payload size */
#define DAL_DATA_FWPROG_PAYLOAD_MIN     (1u)

/** @brief Register read response — reg addr byte index */
#define DAL_DATA_RSP_IDX_REG_ADDR       (0u)

/** @brief Register read response — data start byte index */
#define DAL_DATA_RSP_IDX_DATA           (1u)

/** @brief Register read response total size (RegAddr + 4B Data) */
#define DAL_DATA_RSP_SIZE               (5u)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gDATA_bInitialized = D_FALSE;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static U32     DAL_DATA_ExtractU32BE(const U8 *parampu8Buf,
                                     const U32  paramu32Idx);
static BOOL    DAL_DATA_MatchIfaceCode(const U8  *parampu8Code,
                                       const U8  *parampu8Target);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the DAL data handler module.
 */
EStatus DAL_DATA_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    gDATA_bInitialized = D_TRUE;

    return eStatus;
}

/**
 * @brief  Identifies the target peripheral from packet Interface Code.
 */
EStatus DAL_DATA_GetIfaceID(const AyarPacket_t *parampstPacket,
                                  EIfaceID     *parampeIfaceID)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstPacket == D_NULL) || (parampeIfaceID == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Default to unknown */
        *parampeIfaceID = E_IFACE_UNKNOWN;

        if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                    (const U8 *)D_IFACE_CODE_SPIA) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_SPIA;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_SPIB) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_SPIB;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_I2CC) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_I2CC;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_PMBX) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_PMBX;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_FWRX) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_FWRX;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_FWPG) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_FWPG;
        }
        else if (DAL_DATA_MatchIfaceCode(parampstPacket->au8InterfaceCode,
                                         (const U8 *)D_IFACE_CODE_SYSC) == D_TRUE)
        {
            *parampeIfaceID = E_IFACE_SYSC;
        }
        else
        {
            eStatus = D_ERR_APP(ERR_APP_INVALID_IFACE);
        }
    }

    return eStatus;
}

/**
 * @brief  Extracts register operation parameters from packet payload.
 */
EStatus DAL_DATA_ExtractRegOp(const AyarPacket_t *parampstPacket,
                                    RegOpParams_t *parampstRegOp)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstPacket == D_NULL) ||
        (parampstRegOp  == D_NULL) ||
        (parampstPacket->pu8Data == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Determine read or write based on command code */
        if (parampstPacket->u8Command == D_CMD_REG_WRITE)
        {
            if (parampstPacket->u32PacketLength < DAL_DATA_REG_WRITE_PAYLOAD_MIN)
            {
                eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
            }
            else
            {
                parampstRegOp->u8DevAddr  =
                    parampstPacket->pu8Data[DAL_DATA_REG_IDX_DEV_ADDR];
                parampstRegOp->u8RegAddr  =
                    parampstPacket->pu8Data[DAL_DATA_REG_IDX_REG_ADDR];
                parampstRegOp->u32Data    =
                    DAL_DATA_ExtractU32BE(parampstPacket->pu8Data,
                                         DAL_DATA_REG_IDX_DATA);
                parampstRegOp->u8IsWrite  = D_TRUE;
            }
        }
        else if (parampstPacket->u8Command == D_CMD_REG_READ)
        {
            if (parampstPacket->u32PacketLength < DAL_DATA_REG_READ_PAYLOAD_MIN)
            {
                eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
            }
            else
            {
                parampstRegOp->u8DevAddr  =
                    parampstPacket->pu8Data[DAL_DATA_REG_IDX_DEV_ADDR];
                parampstRegOp->u8RegAddr  =
                    parampstPacket->pu8Data[DAL_DATA_REG_IDX_REG_ADDR];
                parampstRegOp->u32Data    = 0u;
                parampstRegOp->u8IsWrite  = D_FALSE;
            }
        }
        else
        {
            eStatus = D_ERR_APP(ERR_APP_INVALID_CMD);
        }
    }

    return eStatus;
}

/**
 * @brief  Extracts FW chunk parameters from packet payload.
 */
EStatus DAL_DATA_ExtractFWChunk(const AyarPacket_t  *parampstPacket,
                                      FWChunkParams_t *parampstFWChunk)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstPacket  == D_NULL) ||
        (parampstFWChunk == D_NULL) ||
        (parampstPacket->pu8Data == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (parampstPacket->u32PacketLength < DAL_DATA_FW_CHUNK_HDR_SIZE)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
    }
    else
    {
        /* Extract total FW size from bytes 0-3 */
        parampstFWChunk->u32TotalFWSize =
            DAL_DATA_ExtractU32BE(parampstPacket->pu8Data,
                                  DAL_DATA_FW_IDX_TOTAL_SIZE);

        /* Validate FW size range */
        if ((parampstFWChunk->u32TotalFWSize < D_MIN_FW_SIZE) ||
            (parampstFWChunk->u32TotalFWSize > D_MAX_FW_SIZE))
        {
            eStatus = D_ERR_APP(ERR_APP_FW_SIZE);
        }
        else
        {
            /* Extract chunk offset from bytes 4-7 */
            parampstFWChunk->u32ChunkOffset =
                DAL_DATA_ExtractU32BE(parampstPacket->pu8Data,
                                      DAL_DATA_FW_IDX_CHUNK_OFFSET);

            /* Point to chunk data — zero copy */
            parampstFWChunk->pu8ChunkData =
                &parampstPacket->pu8Data[DAL_DATA_FW_IDX_CHUNK_DATA];

            parampstFWChunk->u32ChunkLen  =
                parampstPacket->u32PacketLength - DAL_DATA_FW_CHUNK_HDR_SIZE;
        }
    }

    return eStatus;
}

/**
 * @brief  Extracts FW programming parameters from packet payload.
 */
EStatus DAL_DATA_ExtractFWProg(const AyarPacket_t *parampstPacket,
                                     FWProgParams_t *parampstFWProg)
{
    EStatus eStatus    = ERR_STATUS_OK;
    U8      u8Target   = 0u;

    if ((parampstPacket == D_NULL) ||
        (parampstFWProg == D_NULL) ||
        (parampstPacket->pu8Data == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (parampstPacket->u32PacketLength < DAL_DATA_FWPROG_PAYLOAD_MIN)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
    }
    else
    {
        u8Target = parampstPacket->pu8Data[DAL_DATA_FWPROG_IDX_TARGET];

        if (u8Target == (U8)E_FLASH_PMOD1)
        {
            parampstFWProg->eFlashTarget = E_FLASH_PMOD1;
        }
        else if (u8Target == (U8)E_FLASH_PMOD2)
        {
            parampstFWProg->eFlashTarget = E_FLASH_PMOD2;
        }
        else if (u8Target == (U8)E_FLASH_PMOD1_PMOD2)
        {
            parampstFWProg->eFlashTarget = E_FLASH_PMOD1_PMOD2;
        }
        else
        {
            eStatus = D_ERR_APP(ERR_APP_INVALID_CMD);
        }
    }

    return eStatus;
}

/**
 * @brief  Builds a register read response payload into AyarPacket_t.
 */
EStatus DAL_DATA_BuildRegResponse(const U8           paramu8RegAddr,
                                  const U32          paramu32ReadData,
                                        AyarPacket_t *parampstPacket,
                                        U8           *parampu8DataBuf,
                                  const U32          paramu32BufSize)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstPacket  == D_NULL) ||
        (parampu8DataBuf == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu32BufSize < DAL_DATA_RSP_SIZE)
    {
        eStatus = D_ERR_HAL(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /* Build response payload — [RegAddr(1B)][Data(4B big-endian)] */
        parampu8DataBuf[DAL_DATA_RSP_IDX_REG_ADDR]      = paramu8RegAddr;
        parampu8DataBuf[DAL_DATA_RSP_IDX_DATA + 0u]     = D_BYTE3(paramu32ReadData);
        parampu8DataBuf[DAL_DATA_RSP_IDX_DATA + 1u]     = D_BYTE2(paramu32ReadData);
        parampu8DataBuf[DAL_DATA_RSP_IDX_DATA + 2u]     = D_BYTE1(paramu32ReadData);
        parampu8DataBuf[DAL_DATA_RSP_IDX_DATA + 3u]     = D_BYTE0(paramu32ReadData);

        /* Update packet data pointer and length */
        parampstPacket->pu8Data         = parampu8DataBuf;
        parampstPacket->u32PacketLength = DAL_DATA_RSP_SIZE;
        parampstPacket->u8Command       = D_CMD_REG_READ;
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Extracts a U32 from 4 big-endian bytes at given index in buffer.
 */
static U32 DAL_DATA_ExtractU32BE(const U8 *parampu8Buf,
                                 const U32  paramu32Idx)
{
    U32 u32Val = 0u;

    u32Val  = ((U32)parampu8Buf[paramu32Idx]        << 24u);
    u32Val |= ((U32)parampu8Buf[paramu32Idx + 1u]   << 16u);
    u32Val |= ((U32)parampu8Buf[paramu32Idx + 2u]   <<  8u);
    u32Val |=  (U32)parampu8Buf[paramu32Idx + 3u];

    return u32Val;
}

/**
 * @brief  Compares 3-byte Interface Code against target string.
 *         Returns D_TRUE if match, D_FALSE otherwise.
 */
static BOOL DAL_DATA_MatchIfaceCode(const U8 *parampu8Code,
                                    const U8 *parampu8Target)
{
    BOOL bMatch = D_FALSE;

    if ((parampu8Code   != D_NULL) &&
        (parampu8Target != D_NULL))
    {
        if ((parampu8Code[0u] == parampu8Target[0u]) &&
            (parampu8Code[1u] == parampu8Target[1u]) &&
            (parampu8Code[2u] == parampu8Target[2u]))
        {
            bMatch = D_TRUE;
        }
    }

    return bMatch;
}