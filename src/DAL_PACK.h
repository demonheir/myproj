/**
 ******************************************************************************
 * @file    DAL_PACK.h
 * @brief   DAL Packet Handler — Public Interface
 *
 * @details Exposes public API for Ayar Protocol packet operations.
 *          Responsibilities:
 *          1. Parse  — raw TCP byte buffer → AyarPacket_t
 *          2. Build  — AyarPacket_t        → raw TCP byte buffer
 *          3. Validate — frame integrity check (Start, Stop, XOR, Length, SeqNum)
 *          4. Sequence Number tracking and validation
 *
 *          Ayar Protocol Wire Format:
 *          Word1 : [StartByte(8)][InterfaceCode(24)]
 *          Word2 : [ProtocolVer(8)][Command(8)][SeqNum(8)][Checksum(8)]
 *          Word3 : [PacketLength(32)]
 *          Word3+: [Data[0:N]][StopByte(8)]
 *
 * @note    No extern variables.
 *          No HW access. No FreeRTOS calls. No LWIP calls.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef DAL_PACK_H
#define DAL_PACK_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the DAL packet handler module.
 *         Resets sequence number tracking to initial state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 */
EStatus DAL_PACK_Init(void);

/**
 * @brief  Parses a raw TCP receive buffer into an AyarPacket_t structure.
 *         Performs full frame validation:
 *         — Start Byte check
 *         — Stop Byte check
 *         — XOR Checksum verification
 *         — Packet Length bounds check
 *         — Sequence Number continuity check
 *         Data pointer in AyarPacket_t points into parampu8RawBuf directly.
 *         No copy performed — zero copy design.
 *
 * @param  parampu8RawBuf    Pointer to raw received TCP byte buffer
 * @param  paramu32RawLen    Total length of raw buffer in bytes
 * @param  parampstPacket    Pointer to AyarPacket_t to populate
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_APP(ERR_APP_PKT_START_BYTE) on bad start
 *                           D_ERR_APP(ERR_APP_PKT_STOP_BYTE)  on bad stop
 *                           D_ERR_APP(ERR_APP_PKT_CHECKSUM)   on bad checksum
 *                           D_ERR_APP(ERR_APP_PKT_LENGTH)     on bad length
 *                           D_ERR_APP(ERR_APP_SEQ_MISMATCH)   on seq error
 */
EStatus DAL_PACK_Parse(const U8          *parampu8RawBuf,
                       const U32          paramu32RawLen,
                             AyarPacket_t *parampstPacket);

/**
 * @brief  Builds a raw TCP transmit buffer from an AyarPacket_t structure.
 *         Calculates and inserts XOR checksum automatically.
 *         Caller must ensure parampu8RawBuf is large enough:
 *         Minimum size = D_PACKET_MIN_SIZE + parampstPacket->u32PacketLength
 *
 * @param  parampstPacket    Pointer to populated AyarPacket_t (const — not modified)
 * @param  parampu8RawBuf    Pointer to output buffer for raw bytes
 * @param  paramu32RawLen    Pointer to store final built packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 *                           D_ERR_APP(ERR_APP_PKT_LENGTH) if data too large
 */
EStatus DAL_PACK_Build(const AyarPacket_t *parampstPacket,
                             U8           *parampu8RawBuf,
                             U32          *paramu32RawLen);

/**
 * @brief  Validates only the XOR checksum of a parsed packet.
 *         Used for quick re-validation before forwarding to SVC layer.
 *
 * @param  parampstPacket    Pointer to AyarPacket_t to validate
 * @return EStatus           ERR_STATUS_OK if checksum valid
 *                           D_ERR_APP(ERR_APP_PKT_CHECKSUM) if invalid
 */
EStatus DAL_PACK_ValidateChecksum(const AyarPacket_t *parampstPacket);

/**
 * @brief  Builds an ACK packet for a successfully processed chunk.
 *         Interface code and sequence number echoed from received packet.
 *
 * @param  parampstRxPacket  Pointer to received packet (to echo SeqNum + IFace)
 * @param  parampu8RawBuf    Pointer to output buffer for ACK bytes
 * @param  paramu32RawLen    Pointer to store final ACK packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 */
EStatus DAL_PACK_BuildACK(const AyarPacket_t *parampstRxPacket,
                                U8           *parampu8RawBuf,
                                U32          *paramu32RawLen);

/**
 * @brief  Builds a NACK packet for a failed chunk.
 *         Includes EStatus error code in payload for GUI diagnostics.
 *
 * @param  parampstRxPacket  Pointer to received packet (to echo SeqNum + IFace)
 * @param  paramErrStatus    EStatus error code to include in NACK payload
 * @param  parampu8RawBuf    Pointer to output buffer for NACK bytes
 * @param  paramu32RawLen    Pointer to store final NACK packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 */
EStatus DAL_PACK_BuildNACK(const AyarPacket_t *parampstRxPacket,
                           const EStatus       paramErrStatus,
                                 U8           *parampu8RawBuf,
                                 U32          *paramu32RawLen);

/**
 * @brief  Builds a transfer complete notification packet (CMD_FW_XFER_DONE).
 *         Sent after last FW chunk has been successfully staged.
 *
 * @param  paramu8SeqNum     Sequence number of the last received chunk
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 */
EStatus DAL_PACK_BuildXferDone(const U8   paramu8SeqNum,
                                     U8  *parampu8RawBuf,
                                     U32 *paramu32RawLen);

/**
 * @brief  Builds a programming complete notification packet (CMD_FW_PROG_DONE).
 *         Sent after DMA programming has completed successfully.
 *
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 */
EStatus DAL_PACK_BuildProgDone(U8  *parampu8RawBuf,
                               U32 *paramu32RawLen);

/**
 * @brief  Builds a programming failure notification packet (CMD_FW_PROG_FAIL).
 *         Sent when DMA programming fails.
 *
 * @param  paramErrStatus    EStatus error code describing failure reason
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer is NULL
 */
EStatus DAL_PACK_BuildProgFail(const EStatus  paramErrStatus,
                                     U8      *parampu8RawBuf,
                                     U32     *paramu32RawLen);

/**
 * @brief  Resets the internal sequence number tracker.
 *         Called at start of a new FW transfer session.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK always
 */
EStatus DAL_PACK_ResetSeqNum(void);

/**
 * @brief  Builds a solicited status response packet (CMD_STATUS_RSP).
 *         Sent in response to a STATUS_REQ command from GUI.
 *         Contains full SystemStatus_t payload — 24 bytes.
 *
 * @param  parampstStatus    Pointer to SystemStatus_t to serialize
 * @param  paramu8SeqNum     Sequence number from received STATUS_REQ
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 */
EStatus DAL_PACK_BuildStatusRsp(const SystemStatus_t *parampstStatus,
                                const U8              paramu8SeqNum,
                                      U8             *parampu8RawBuf,
                                      U32            *paramu32RawLen);

/**
 * @brief  Builds an unsolicited heartbeat packet (CMD_HEARTBEAT).
 *         Sent periodically by StatMonitor Task to prevent GUI timeout.
 *         Contains minimal SystemStatus_t payload — state + percent only.
 *
 * @param  parampstStatus    Pointer to SystemStatus_t to serialize
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 */
EStatus DAL_PACK_BuildHeartbeat(const SystemStatus_t *parampstStatus,
                                      U8             *parampu8RawBuf,
                                      U32            *paramu32RawLen);

/**
 * @brief  Builds a progress update packet (CMD_PROGRESS).
 *         Sent during FW upload and DMA programming by ProgManager Task.
 *         Contains progress percentage and current system state.
 *
 * @param  paramu8Percent    Progress percentage (0-100)
 * @param  parameState       Current system state
 * @param  parampu8RawBuf    Pointer to output buffer
 * @param  paramu32RawLen    Pointer to store final packet length
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if any pointer NULL
 *                           D_ERR_APP(ERR_OUT_OF_BOUNDS) if percent > 100
 */
EStatus DAL_PACK_BuildProgress(const U8   paramu8Percent,
                               const U8   paramu8State,
                                     U8  *parampu8RawBuf,
                                     U32 *paramu32RawLen);

#endif /* DAL_PACK_H */