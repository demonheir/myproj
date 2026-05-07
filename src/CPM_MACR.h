/**
 ******************************************************************************
 * @file    CPM_MACR.h
 * @brief   Common Macro Definitions — Project Wide
 *
 * @details Defines all D_ prefixed macros used across all layers.
 *          Covers protocol constants, buffer sizes, retry limits,
 *          timeout values, and error propagation macros.
 *          Depends on CPM_TYPE.h and CPM_UTIL.h.
 *
 * @note    NO function prototypes.
 *          NO layer logic.
 *          NO extern variables.
 *          All macros follow D_NAME convention (Coding Standard Section 2.2).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef CPM_MACR_H
#define CPM_MACR_H

#include "CPM_TYPE.h"

/*============================================================================
 * AYAR PROTOCOL — FRAME CONSTANTS
 *===========================================================================*/

/** @brief Ayar Protocol Start Byte — fixed value */
#define D_PACKET_START_BYTE             (0x55u)

/** @brief Ayar Protocol Stop Byte — fixed value */
#define D_PACKET_STOP_BYTE              (0x0Du)

/** @brief Protocol Version — current version */
#define D_PROTOCOL_VERSION              (0x01u)

/** @brief Interface code length in bytes (3-byte ASCII) */
#define D_IFACE_CODE_LEN                (3u)

/** @brief Minimum valid packet size in bytes
 *         Word1(4) + Word2(4) + Word3(4) + StopByte(1) = 13 bytes */
#define D_PACKET_MIN_SIZE               (13u)

/** @brief Maximum data payload size per packet */
#define D_PACKET_MAX_DATA_SIZE          (4096u)

/*============================================================================
 * AYAR PROTOCOL — INTERFACE CODE DEFINITIONS
 * 3-byte ASCII strings identifying each peripheral interface
 *===========================================================================*/

/** @brief Interface code for SPI-A (PMOD1) */
#define D_IFACE_CODE_SPIA               "SPA"

/** @brief Interface code for SPI-B (PMOD2) */
#define D_IFACE_CODE_SPIB               "SPB"

/** @brief Interface code for I2C (PMOD3) */
#define D_IFACE_CODE_I2CC               "I2C"

/** @brief Interface code for PMBus (PMOD4) */
#define D_IFACE_CODE_PMBX               "PMB"

/** @brief Interface code for FW Receiver */
#define D_IFACE_CODE_FWRX               "FWR"

/** @brief Interface code for FW Programming */
#define D_IFACE_CODE_FWPG               "FWP"

/** @brief Interface code for System commands */
#define D_IFACE_CODE_SYSC               "SYS"

/*============================================================================
 * AYAR PROTOCOL — COMMAND CODES
 *===========================================================================*/

/** @brief Command — Register Read */
#define D_CMD_REG_READ                  (0x01u)

/** @brief Command — Register Write */
#define D_CMD_REG_WRITE                 (0x02u)

/** @brief Command — FW Chunk Data (GUI to KR260) */
#define D_CMD_FW_CHUNK_DATA             (0x10u)

/** @brief Command — FW Chunk ACK (KR260 to GUI) */
#define D_CMD_FW_CHUNK_ACK              (0x11u)

/** @brief Command — FW Chunk NACK (KR260 to GUI) */
#define D_CMD_FW_CHUNK_NACK             (0x12u)

/** @brief Command — FW Transfer Done (KR260 to GUI) */
#define D_CMD_FW_XFER_DONE              (0x13u)

/** @brief Command — FW Program Start (GUI to KR260) */
#define D_CMD_FW_PROG_START             (0x14u)

/** @brief Command — FW Program Done (KR260 to GUI) */
#define D_CMD_FW_PROG_DONE              (0x15u)

/** @brief Command — FW Program Fail (KR260 to GUI) */
#define D_CMD_FW_PROG_FAIL              (0x16u)

/** @brief Command — Status Request (GUI to KR260) */
#define D_CMD_STATUS_REQ                (0x20u)

/** @brief Command — Status Response (KR260 to GUI — reply to STATUS_REQ) */
#define D_CMD_STATUS_RSP                (0x21u)

/** @brief Command — Heartbeat (KR260 to GUI — periodic alive signal) */
#define D_CMD_HEARTBEAT                 (0x22u)

/** @brief Command — Progress Update (KR260 to GUI — during FW ops) */
#define D_CMD_PROGRESS                  (0x23u)

/** @brief Command — Abort */
#define D_CMD_ABORT                     (0x30u)

/** @brief Command — Reset */
#define D_CMD_RESET                     (0x31u)

/*============================================================================
 * FW TRANSFER — BUFFER AND SIZE CONSTANTS
 *===========================================================================*/

/** @brief FW Reception chunk size — aligned to eMMC page size (4KB) */
#define D_FW_CHUNK_SIZE                 (4096u)

/** @brief DMA transfer buffer size — maximizes DMA throughput (64KB) */
#define D_DMA_BUF_SIZE                  (65536u)

/** @brief Number of Ping-Pong buffers (always 2) */
#define D_PINGPONG_BUF_COUNT            (2u)

/** @brief Maximum FW binary size supported (32MB) */
#define D_MAX_FW_SIZE                   (33554432ul)

/** @brief Maximum number of chunks for a 32MB FW binary */
#define D_MAX_CHUNK_COUNT               (D_MAX_FW_SIZE / D_FW_CHUNK_SIZE)

/** @brief Minimum FW binary size (4MB) */
#define D_MIN_FW_SIZE                   (4194304ul)

/*============================================================================
 * RETRY AND TIMEOUT CONSTANTS
 *===========================================================================*/

/** @brief Maximum chunk retransmit attempts before ABORT */
#define D_MAX_CHUNK_RETRY               (3u)

/** @brief TCP receive timeout in milliseconds */
#define D_TCP_RX_TIMEOUT_MS             (5000u)

/** @brief TCP send timeout in milliseconds */
#define D_TCP_TX_TIMEOUT_MS             (5000u)

/** @brief DMA transfer timeout in milliseconds */
#define D_DMA_TIMEOUT_MS                (10000u)

/** @brief eMMC write timeout in milliseconds */
#define D_EMMC_WRITE_TIMEOUT_MS         (3000u)

/** @brief Storage decision threshold —
 *         FW size below this → DDR4, above → eMMC */
#define D_STORAGE_DDR4_THRESHOLD        (16777216ul)   /* 16MB */

/*============================================================================
 * ERROR PROPAGATION MACROS
 * As per Error Handling Spec — bit-shift per layer
 *===========================================================================*/

/**
 * @brief Encodes a HAL layer error into bits 7:0 of EStatus.
 * @param E  Raw error code (U8 range)
 */
#define D_ERR_HAL(E)                    ((EStatus)((E) & 0xFFu))

/**
 * @brief Encodes an IC Driver layer error into bits 15:8 of EStatus.
 * @param E  Raw error code (U8 range)
 */
#define D_ERR_DRV(E)                    ((EStatus)(((E) & 0xFFu) << 8u))

/**
 * @brief Encodes an Application layer error into bits 23:16 of EStatus.
 * @param E  Raw error code (U8 range)
 */
#define D_ERR_APP(E)                    ((EStatus)(((E) & 0xFFu) << 16u))

/**
 * @brief Encodes a Miscellaneous error into bits 31:24 of EStatus.
 * @param E  Raw error code (U8 range)
 */
#define D_ERR_MISC(E)                   ((EStatus)(((E) & 0xFFu) << 24u))

/**
 * @brief Extracts the HAL layer byte from a full EStatus code.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_ERR_GET_HAL(STATUS)           ((U8)((STATUS) & 0xFFu))

/**
 * @brief Extracts the IC Driver byte from a full EStatus code.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_ERR_GET_DRV(STATUS)           ((U8)(((STATUS) >> 8u)  & 0xFFu))

/**
 * @brief Extracts the Application byte from a full EStatus code.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_ERR_GET_APP(STATUS)           ((U8)(((STATUS) >> 16u) & 0xFFu))

/**
 * @brief Extracts the Miscellaneous byte from a full EStatus code.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_ERR_GET_MISC(STATUS)          ((U8)(((STATUS) >> 24u) & 0xFFu))

/**
 * @brief Checks if an EStatus value indicates success.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_IS_OK(STATUS)                 ((STATUS) == 0u)

/**
 * @brief Checks if an EStatus value indicates any error.
 * @param STATUS  Full 32-bit EStatus value
 */
#define D_IS_ERR(STATUS)                ((STATUS) != 0u)

/*============================================================================
 * DMA EVENT BIT FLAGS
 * Used with FreeRTOS Event Groups in ProgramManager Task
 *===========================================================================*/

/** @brief Event bit — DMA Channel 1 transfer complete */
#define D_DMA_CH1_COMPLETE              (0x01u)

/** @brief Event bit — DMA Channel 2 transfer complete */
#define D_DMA_CH2_COMPLETE              (0x02u)

/** @brief Event bit — Both DMA channels complete (for dual DMA swap) */
#define D_DMA_ALL_COMPLETE              (D_DMA_CH1_COMPLETE | D_DMA_CH2_COMPLETE)

#endif /* CPM_MACR_H */