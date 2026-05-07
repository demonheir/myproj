/**
 ******************************************************************************
 * @file    DAL_PACK.c
 * @brief   DAL Packet Handler — Implementation
 *
 * @details Implements Ayar Protocol packet parse, build, validate operations.
 *          Zero-copy parse design — data pointer in AyarPacket_t points
 *          directly into the raw receive buffer.
 *          Checksum = XOR of all bytes from InterfaceCode through SeqNum.
 *          (Excludes: StartByte, Checksum itself, StopByte.)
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

#include "DAL_PACK.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Byte index of Start Byte in raw buffer */
#define DAL_PACK_IDX_START              (0u)

/** @brief Byte index of Interface Code byte 0 */
#define DAL_PACK_IDX_IFACE_0            (1u)

/** @brief Byte index of Interface Code byte 1 */
#define DAL_PACK_IDX_IFACE_1            (2u)

/** @brief Byte index of Interface Code byte 2 */
#define DAL_PACK_IDX_IFACE_2            (3u)

/** @brief Byte index of Protocol Version */
#define DAL_PACK_IDX_PROTO_VER          (4u)

/** @brief Byte index of Command */
#define DAL_PACK_IDX_COMMAND            (5u)

/** @brief Byte index of Sequence Number */
#define DAL_PACK_IDX_SEQ_NUM            (6u)

/** @brief Byte index of Checksum */
#define DAL_PACK_IDX_CHECKSUM           (7u)

/** @brief Byte index of Packet Length MSB (byte 3) */
#define DAL_PACK_IDX_LEN_B3             (8u)

/** @brief Byte index of Packet Length byte 2 */
#define DAL_PACK_IDX_LEN_B2             (9u)

/** @brief Byte index of Packet Length byte 1 */
#define DAL_PACK_IDX_LEN_B1             (10u)

/** @brief Byte index of Packet Length LSB (byte 0) */
#define DAL_PACK_IDX_LEN_B0             (11u)

/** @brief Byte index where data payload starts */
#define DAL_PACK_IDX_DATA_START         (12u)

/** @brief Header size before data payload in bytes */
#define DAL_PACK_HEADER_SIZE            (12u)

/** @brief Stop byte size in bytes */
#define DAL_PACK_STOP_BYTE_SIZE         (1u)

/** @brief Minimum raw buffer size with no data payload */
#define DAL_PACK_MIN_RAW_SIZE           (D_PACKET_MIN_SIZE)

/** @brief Initial expected sequence number at session start */
#define DAL_PACK_SEQ_NUM_INIT           (1u)

/** @brief Maximum sequence number before wrap to 1 */
#define DAL_PACK_SEQ_NUM_MAX            (0xFFu)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

static BOOL gPACK_bInitialized    = D_FALSE;
static U8   gPACK_u8ExpectedSeqNum = DAL_PACK_SEQ_NUM_INIT;

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static U8      DAL_PACK_CalcChecksum(const U8 *parampu8RawBuf,
                                     const U32  paramu32RawLen);
static U32     DAL_PACK_AssembleU32(const U8 *parampu8Buf,
                                    const U32  paramu32Idx);
static EStatus DAL_PACK_BuildBase(const U8  *parampu8IfaceCode,
                                  const U8   paramu8Command,
                                  const U8   paramu8SeqNum,
                                  const U8  *parampu8Data,
                                  const U32  paramu32DataLen,
                                        U8  *parampu8RawBuf,
                                        U32 *paramu32RawLen);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the DAL packet handler module.
 */
EStatus DAL_PACK_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    gPACK_bInitialized     = D_TRUE;
    gPACK_u8ExpectedSeqNum = DAL_PACK_SEQ_NUM_INIT;

    return eStatus;
}

/**
 * @brief  Parses a raw TCP receive buffer into an AyarPacket_t structure.
 */
EStatus DAL_PACK_Parse(const U8          *parampu8RawBuf,
                       const U32          paramu32RawLen,
                             AyarPacket_t *parampstPacket)
{
    EStatus eStatus       = ERR_STATUS_OK;
    U8      u8CalcChksum  = 0u;
    U32     u32DataLen    = 0u;
    U32     u32StopIdx    = 0u;

    if ((parampu8RawBuf == D_NULL) || (parampstPacket == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu32RawLen < DAL_PACK_MIN_RAW_SIZE)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
    }
    else if (parampu8RawBuf[DAL_PACK_IDX_START] != D_PACKET_START_BYTE)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_START_BYTE);
    }
    else
    {
        /* Extract packet length from bytes 8-11 (big endian) */
        u32DataLen = DAL_PACK_AssembleU32(parampu8RawBuf, DAL_PACK_IDX_LEN_B3);

        /* Validate total raw buffer length */
        if (paramu32RawLen < (DAL_PACK_HEADER_SIZE +
                              u32DataLen +
                              DAL_PACK_STOP_BYTE_SIZE))
        {
            eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
        }
        else
        {
            /* Check stop byte position */
            u32StopIdx = DAL_PACK_IDX_DATA_START + u32DataLen;

            if (parampu8RawBuf[u32StopIdx] != D_PACKET_STOP_BYTE)
            {
                eStatus = D_ERR_APP(ERR_APP_PKT_STOP_BYTE);
            }
            else
            {
                /* Validate XOR checksum */
                u8CalcChksum = DAL_PACK_CalcChecksum(parampu8RawBuf,
                                                     paramu32RawLen);

                if (u8CalcChksum != parampu8RawBuf[DAL_PACK_IDX_CHECKSUM])
                {
                    eStatus = D_ERR_APP(ERR_APP_PKT_CHECKSUM);
                }
                else if (parampu8RawBuf[DAL_PACK_IDX_SEQ_NUM] !=
                         gPACK_u8ExpectedSeqNum)
                {
                    eStatus = D_ERR_APP(ERR_APP_SEQ_MISMATCH);
                }
                else
                {
                    /* Populate AyarPacket_t — zero copy for data field */
                    parampstPacket->u8StartByte             =
                        parampu8RawBuf[DAL_PACK_IDX_START];
                    parampstPacket->au8InterfaceCode[0u]    =
                        parampu8RawBuf[DAL_PACK_IDX_IFACE_0];
                    parampstPacket->au8InterfaceCode[1u]    =
                        parampu8RawBuf[DAL_PACK_IDX_IFACE_1];
                    parampstPacket->au8InterfaceCode[2u]    =
                        parampu8RawBuf[DAL_PACK_IDX_IFACE_2];
                    parampstPacket->u8ProtocolVer           =
                        parampu8RawBuf[DAL_PACK_IDX_PROTO_VER];
                    parampstPacket->u8Command               =
                        parampu8RawBuf[DAL_PACK_IDX_COMMAND];
                    parampstPacket->u8SeqNum                =
                        parampu8RawBuf[DAL_PACK_IDX_SEQ_NUM];
                    parampstPacket->u8Checksum              =
                        parampu8RawBuf[DAL_PACK_IDX_CHECKSUM];
                    parampstPacket->u32PacketLength         = u32DataLen;
                    parampstPacket->u8StopByte              =
                        parampu8RawBuf[u32StopIdx];

                    /* Zero copy — point directly into raw buffer */
                    if (u32DataLen > 0u)
                    {
                        parampstPacket->pu8Data =
                            (U8 *)&parampu8RawBuf[DAL_PACK_IDX_DATA_START];
                    }
                    else
                    {
                        parampstPacket->pu8Data = D_NULL;
                    }

                    /* Advance expected sequence number */
                    if (gPACK_u8ExpectedSeqNum >= DAL_PACK_SEQ_NUM_MAX)
                    {
                        gPACK_u8ExpectedSeqNum = DAL_PACK_SEQ_NUM_INIT;
                    }
                    else
                    {
                        gPACK_u8ExpectedSeqNum++;
                    }
                }
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Builds a raw TCP transmit buffer from an AyarPacket_t structure.
 */
EStatus DAL_PACK_Build(const AyarPacket_t *parampstPacket,
                             U8           *parampu8RawBuf,
                             U32          *paramu32RawLen)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstPacket == D_NULL) ||
        (parampu8RawBuf == D_NULL) ||
        (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (parampstPacket->u32PacketLength > D_PACKET_MAX_DATA_SIZE)
    {
        eStatus = D_ERR_APP(ERR_APP_PKT_LENGTH);
    }
    else
    {
        eStatus = DAL_PACK_BuildBase(parampstPacket->au8InterfaceCode,
                                     parampstPacket->u8Command,
                                     parampstPacket->u8SeqNum,
                                     parampstPacket->pu8Data,
                                     parampstPacket->u32PacketLength,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Validates only the XOR checksum of a parsed packet.
 */
EStatus DAL_PACK_ValidateChecksum(const AyarPacket_t *parampstPacket)
{
    EStatus eStatus      = ERR_STATUS_OK;
    U8      u8CalcChksum = 0u;
    U8      au8TempBuf[D_PACKET_MIN_SIZE];
    U32     u32TempLen   = 0u;

    if (parampstPacket == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Rebuild header bytes for checksum calculation */
        au8TempBuf[DAL_PACK_IDX_IFACE_0]   =
            parampstPacket->au8InterfaceCode[0u];
        au8TempBuf[DAL_PACK_IDX_IFACE_1]   =
            parampstPacket->au8InterfaceCode[1u];
        au8TempBuf[DAL_PACK_IDX_IFACE_2]   =
            parampstPacket->au8InterfaceCode[2u];
        au8TempBuf[DAL_PACK_IDX_PROTO_VER] = parampstPacket->u8ProtocolVer;
        au8TempBuf[DAL_PACK_IDX_COMMAND]   = parampstPacket->u8Command;
        au8TempBuf[DAL_PACK_IDX_SEQ_NUM]   = parampstPacket->u8SeqNum;
        au8TempBuf[DAL_PACK_IDX_CHECKSUM]  = parampstPacket->u8Checksum;

        u32TempLen = DAL_PACK_MIN_RAW_SIZE;

        u8CalcChksum = DAL_PACK_CalcChecksum(au8TempBuf, u32TempLen);

        if (u8CalcChksum != parampstPacket->u8Checksum)
        {
            eStatus = D_ERR_APP(ERR_APP_PKT_CHECKSUM);
        }
    }

    return eStatus;
}

/**
 * @brief  Builds an ACK packet for a successfully processed chunk.
 */
EStatus DAL_PACK_BuildACK(const AyarPacket_t *parampstRxPacket,
                                U8           *parampu8RawBuf,
                                U32          *paramu32RawLen)
{
    EStatus eStatus = ERR_STATUS_OK;

    if ((parampstRxPacket == D_NULL) ||
        (parampu8RawBuf   == D_NULL) ||
        (paramu32RawLen   == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* ACK has no data payload — length = 0 */
        eStatus = DAL_PACK_BuildBase(parampstRxPacket->au8InterfaceCode,
                                     D_CMD_FW_CHUNK_ACK,
                                     parampstRxPacket->u8SeqNum,
                                     D_NULL,
                                     0u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds a NACK packet for a failed chunk.
 */
EStatus DAL_PACK_BuildNACK(const AyarPacket_t *parampstRxPacket,
                           const EStatus       paramErrStatus,
                                 U8           *parampu8RawBuf,
                                 U32          *paramu32RawLen)
{
    EStatus eStatus             = ERR_STATUS_OK;
    U8      au8ErrPayload[4u];

    if ((parampstRxPacket == D_NULL) ||
        (parampu8RawBuf   == D_NULL) ||
        (paramu32RawLen   == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Pack EStatus into 4-byte big-endian payload */
        au8ErrPayload[0u] = D_BYTE3(paramErrStatus);
        au8ErrPayload[1u] = D_BYTE2(paramErrStatus);
        au8ErrPayload[2u] = D_BYTE1(paramErrStatus);
        au8ErrPayload[3u] = D_BYTE0(paramErrStatus);

        eStatus = DAL_PACK_BuildBase(parampstRxPacket->au8InterfaceCode,
                                     D_CMD_FW_CHUNK_NACK,
                                     parampstRxPacket->u8SeqNum,
                                     au8ErrPayload,
                                     4u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds a transfer complete notification packet.
 */
EStatus DAL_PACK_BuildXferDone(const U8   paramu8SeqNum,
                                     U8  *parampu8RawBuf,
                                     U32 *paramu32RawLen)
{
    EStatus eStatus              = ERR_STATUS_OK;
    U8      au8IfaceCode[3u];

    if ((parampu8RawBuf == D_NULL) || (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_FWRX[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_FWRX[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_FWRX[2u];

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_FW_XFER_DONE,
                                     paramu8SeqNum,
                                     D_NULL,
                                     0u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds a programming complete notification packet.
 */
EStatus DAL_PACK_BuildProgDone(U8  *parampu8RawBuf,
                               U32 *paramu32RawLen)
{
    EStatus eStatus              = ERR_STATUS_OK;
    U8      au8IfaceCode[3u];

    if ((parampu8RawBuf == D_NULL) || (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_FWPG[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_FWPG[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_FWPG[2u];

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_FW_PROG_DONE,
                                     0u,
                                     D_NULL,
                                     0u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds a programming failure notification packet.
 */
EStatus DAL_PACK_BuildProgFail(const EStatus  paramErrStatus,
                                     U8      *parampu8RawBuf,
                                     U32     *paramu32RawLen)
{
    EStatus eStatus              = ERR_STATUS_OK;
    U8      au8IfaceCode[3u];
    U8      au8ErrPayload[4u];

    if ((parampu8RawBuf == D_NULL) || (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_FWPG[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_FWPG[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_FWPG[2u];

        au8ErrPayload[0u] = D_BYTE3(paramErrStatus);
        au8ErrPayload[1u] = D_BYTE2(paramErrStatus);
        au8ErrPayload[2u] = D_BYTE1(paramErrStatus);
        au8ErrPayload[3u] = D_BYTE0(paramErrStatus);

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_FW_PROG_FAIL,
                                     0u,
                                     au8ErrPayload,
                                     4u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Resets internal sequence number tracker.
 */
EStatus DAL_PACK_ResetSeqNum(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    gPACK_u8ExpectedSeqNum = DAL_PACK_SEQ_NUM_INIT;

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Calculates XOR checksum of Ayar Protocol frame.
 *         XOR covers: InterfaceCode(3) + ProtocolVer + Command + SeqNum.
 *         Excludes: StartByte, Checksum itself, Length, Data, StopByte.
 */
static U8 DAL_PACK_CalcChecksum(const U8 *parampu8RawBuf,
                                const U32  paramu32RawLen)
{
    U8 u8Xor = 0u;

    D_UNUSED(paramu32RawLen);

    u8Xor  = parampu8RawBuf[DAL_PACK_IDX_IFACE_0];
    u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_IFACE_1];
    u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_IFACE_2];
    u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_PROTO_VER];
    u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_COMMAND];
    u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_SEQ_NUM];

    return u8Xor;
}

/**
 * @brief  Assembles a U32 from 4 big-endian bytes starting at given index.
 */
static U32 DAL_PACK_AssembleU32(const U8 *parampu8Buf,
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
 * @brief  Base packet builder used by all Build functions.
 *         Assembles header + data + stop byte + checksum into raw buffer.
 */
static EStatus DAL_PACK_BuildBase(const U8  *parampu8IfaceCode,
                                  const U8   paramu8Command,
                                  const U8   paramu8SeqNum,
                                  const U8  *parampu8Data,
                                  const U32  paramu32DataLen,
                                        U8  *parampu8RawBuf,
                                        U32 *paramu32RawLen)
{
    EStatus eStatus = ERR_STATUS_OK;
    U32     u32Idx  = 0u;
    U8      u8Xor   = 0u;
    U32     u32DIdx = 0u;

    if ((parampu8IfaceCode == D_NULL) ||
        (parampu8RawBuf    == D_NULL) ||
        (paramu32RawLen    == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Word 1 — Start Byte + Interface Code */
        parampu8RawBuf[u32Idx] = D_PACKET_START_BYTE;
        u32Idx++;
        parampu8RawBuf[u32Idx] = parampu8IfaceCode[0u];
        u32Idx++;
        parampu8RawBuf[u32Idx] = parampu8IfaceCode[1u];
        u32Idx++;
        parampu8RawBuf[u32Idx] = parampu8IfaceCode[2u];
        u32Idx++;

        /* Word 2 — Protocol Ver + Command + SeqNum + Checksum(placeholder) */
        parampu8RawBuf[u32Idx] = D_PROTOCOL_VERSION;
        u32Idx++;
        parampu8RawBuf[u32Idx] = paramu8Command;
        u32Idx++;
        parampu8RawBuf[u32Idx] = paramu8SeqNum;
        u32Idx++;
        parampu8RawBuf[u32Idx] = 0u;       /* Checksum — filled below */
        u32Idx++;

        /* Word 3 — Packet Length (32-bit big endian) */
        parampu8RawBuf[u32Idx] = D_BYTE3(paramu32DataLen);
        u32Idx++;
        parampu8RawBuf[u32Idx] = D_BYTE2(paramu32DataLen);
        u32Idx++;
        parampu8RawBuf[u32Idx] = D_BYTE1(paramu32DataLen);
        u32Idx++;
        parampu8RawBuf[u32Idx] = D_BYTE0(paramu32DataLen);
        u32Idx++;

        /* Data payload — copy if present */
        if ((parampu8Data != D_NULL) && (paramu32DataLen > 0u))
        {
            for (u32DIdx = 0u; u32DIdx < paramu32DataLen; u32DIdx++)
            {
                parampu8RawBuf[u32Idx] = parampu8Data[u32DIdx];
                u32Idx++;
            }
        }

        /* Stop Byte */
        parampu8RawBuf[u32Idx] = D_PACKET_STOP_BYTE;
        u32Idx++;

        /* Calculate and insert XOR checksum at index 7 */
        u8Xor  = parampu8RawBuf[DAL_PACK_IDX_IFACE_0];
        u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_IFACE_1];
        u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_IFACE_2];
        u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_PROTO_VER];
        u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_COMMAND];
        u8Xor ^= parampu8RawBuf[DAL_PACK_IDX_SEQ_NUM];

        parampu8RawBuf[DAL_PACK_IDX_CHECKSUM] = u8Xor;

        *paramu32RawLen = u32Idx;
    }

    return eStatus;
}

/**
 * @brief  Builds a solicited status response packet (CMD_STATUS_RSP).
 */
EStatus DAL_PACK_BuildStatusRsp(const SystemStatus_t *parampstStatus,
                                const U8              paramu8SeqNum,
                                      U8             *parampu8RawBuf,
                                      U32            *paramu32RawLen)
{
    EStatus eStatus                         = ERR_STATUS_OK;
    U8      au8IfaceCode[D_IFACE_CODE_LEN];
    U8      au8Payload[D_STATUS_PAYLOAD_SIZE];
    U32     u32Idx                          = 0u;

    if ((parampstStatus == D_NULL) ||
        (parampu8RawBuf == D_NULL) ||
        (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Interface Code = "SYS" */
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_SYSC[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_SYSC[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_SYSC[2u];

        /* Serialize SystemStatus_t into payload — big endian */
        au8Payload[u32Idx] = (U8)parampstStatus->eSysState;
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8ActivePeriphs;
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8ProgPercent;
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8FlashTarget;
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32LastError);
        u32Idx++;

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_STATUS_RSP,
                                     paramu8SeqNum,
                                     au8Payload,
                                     D_STATUS_PAYLOAD_SIZE,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds an unsolicited heartbeat packet (CMD_HEARTBEAT).
 */
EStatus DAL_PACK_BuildHeartbeat(const SystemStatus_t *parampstStatus,
                                      U8             *parampu8RawBuf,
                                      U32            *paramu32RawLen)
{
    EStatus eStatus                         = ERR_STATUS_OK;
    U8      au8IfaceCode[D_IFACE_CODE_LEN];
    U8      au8Payload[D_STATUS_PAYLOAD_SIZE];
    U32     u32Idx                          = 0u;

    if ((parampstStatus == D_NULL) ||
        (parampu8RawBuf == D_NULL) ||
        (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Interface Code = "SYS" */
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_SYSC[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_SYSC[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_SYSC[2u];

        /*
         * Heartbeat carries full status payload.
         * Same serialization as StatusRsp.
         * GUI can update its display from heartbeat too.
         */
        au8Payload[u32Idx] = (U8)parampstStatus->eSysState;
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8ActivePeriphs;
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32FWTotalSize);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32FWReceivedBytes);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32ChunksReceived);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32TotalChunks);
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8ProgPercent;
        u32Idx++;
        au8Payload[u32Idx] = parampstStatus->u8FlashTarget;
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE3(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE2(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE1(parampstStatus->u32LastError);
        u32Idx++;
        au8Payload[u32Idx] = D_BYTE0(parampstStatus->u32LastError);
        u32Idx++;

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_HEARTBEAT,
                                     0u,
                                     au8Payload,
                                     D_STATUS_PAYLOAD_SIZE,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}

/**
 * @brief  Builds a progress update packet (CMD_PROGRESS).
 */
EStatus DAL_PACK_BuildProgress(const U8   paramu8Percent,
                               const U8   paramu8State,
                                     U8  *parampu8RawBuf,
                                     U32 *paramu32RawLen)
{
    EStatus eStatus                         = ERR_STATUS_OK;
    U8      au8IfaceCode[D_IFACE_CODE_LEN];
    U8      au8Payload[2u];

    if ((parampu8RawBuf == D_NULL) ||
        (paramu32RawLen == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else if (paramu8Percent > 100u)
    {
        eStatus = D_ERR_APP(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /* Interface Code = "SYS" */
        au8IfaceCode[0u] = (U8)D_IFACE_CODE_SYSC[0u];
        au8IfaceCode[1u] = (U8)D_IFACE_CODE_SYSC[1u];
        au8IfaceCode[2u] = (U8)D_IFACE_CODE_SYSC[2u];

        /* Minimal payload — [Percent(1B)][State(1B)] */
        au8Payload[0u] = paramu8Percent;
        au8Payload[1u] = paramu8State;

        eStatus = DAL_PACK_BuildBase(au8IfaceCode,
                                     D_CMD_PROGRESS,
                                     0u,
                                     au8Payload,
                                     2u,
                                     parampu8RawBuf,
                                     paramu32RawLen);
    }

    return eStatus;
}