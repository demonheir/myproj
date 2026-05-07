/**
 ******************************************************************************
 * @file    CPM_TYPE.h
 * @brief   Common Type Definitions — Project Wide
 *
 * @details Defines all fixed-width types, status types, enumerations,
 *          and common data structures used across all layers.
 *          Depends only on CPM_UTIL.h.
 *
 * @note    NO function prototypes.
 *          NO layer logic.
 *          NO extern variables.
 *          Types follow project naming convention.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef CPM_TYPE_H
#define CPM_TYPE_H

#include "CPM_UTIL.h"

/*============================================================================
 * FIXED-WIDTH TYPE DEFINITIONS
 * As per Coding Standard Section 3.1
 *===========================================================================*/

typedef unsigned char           U8;     /**< Unsigned  8-bit integer */
typedef unsigned short          U16;    /**< Unsigned 16-bit integer */
typedef unsigned long           U32;    /**< Unsigned 32-bit integer */

typedef signed char             S8;     /**< Signed  8-bit integer   */
typedef signed short            S16;    /**< Signed 16-bit integer   */
typedef signed long             S32;    /**< Signed 32-bit integer   */

typedef U8                      BOOL;   /**< Boolean type            */

/*============================================================================
 * STATUS TYPE DEFINITION
 * As per Coding Standard Section 9.1
 *===========================================================================*/

/**
 * @brief Standard status return type for all public APIs.
 *        32-bit to carry full error field (Peripheral HAL / IC Driver /
 *        Application / Miscellaneous — one byte each).
 */
typedef U32                     EStatus;

/*============================================================================
 * STORAGE TARGET ENUMERATION
 *===========================================================================*/

/**
 * @brief Target storage for FW binary staging.
 */
typedef enum
{
    E_STORAGE_EMMC  = 0u,   /**< Stage FW to eMMC  */
    E_STORAGE_DDR4  = 1u    /**< Stage FW to DDR4  */
} EStorageTarget;

/*============================================================================
 * FLASH TARGET ENUMERATION
 *===========================================================================*/

/**
 * @brief Target PMOD for FW programming via DMA.
 */
typedef enum
{
    E_FLASH_PMOD1       = 0u,   /**< Program PMOD1 (SPI-A) only         */
    E_FLASH_PMOD2       = 1u,   /**< Program PMOD2 (SPI-B) only         */
    E_FLASH_PMOD1_PMOD2 = 2u    /**< Program PMOD1 + PMOD2 simultaneously*/
} EFlashTarget;

/*============================================================================
 * DMA CHANNEL ENUMERATION
 *===========================================================================*/

/**
 * @brief DMA channel identifiers for FW programming.
 */
typedef enum
{
    E_DMA_CH1   = 0u,   /**< DMA Channel 1 — feeds PMOD1 */
    E_DMA_CH2   = 1u    /**< DMA Channel 2 — feeds PMOD2 */
} EDmaChannel;

/*============================================================================
 * PING-PONG BUFFER STATE ENUMERATION
 *===========================================================================*/

/**
 * @brief Active buffer selector for Ping-Pong buffer management.
 */
typedef enum
{
    E_PINGPONG_BUF_A = 0u,  /**< Buffer A is active */
    E_PINGPONG_BUF_B = 1u   /**< Buffer B is active */
} EPingPongBuf;

/*============================================================================
 * AYAR PROTOCOL PACKET STRUCTURE
 *===========================================================================*/

/**
 * @brief Ayar Protocol packet structure.
 *        Represents one complete parsed communication packet.
 *
 *  Wire format (per Ayar Protocol spec):
 *  Word1 : [StartByte(8)] [InterfaceCode(24)]
 *  Word2 : [ProtocolVer(8)] [Command(8)] [SeqNum(8)] [Checksum(8)]
 *  Word3 : [PacketLength(32)]
 *  Word3+: [Data[0:N]] [StopByte(8)]
 */
typedef struct
{
    U8      u8StartByte;                /**< Fixed = 0x55                   */
    U8      au8InterfaceCode[3u];       /**< 3-byte ASCII interface ID       */
    U8      u8ProtocolVer;              /**< Protocol version number         */
    U8      u8Command;                  /**< Command code                    */
    U8      u8SeqNum;                   /**< Sequence number (echoed in ACK) */
    U8      u8Checksum;                 /**< XOR checksum of frame           */
    U32     u32PacketLength;            /**< Length of data payload in bytes */
    U8     *pu8Data;                    /**< Pointer to data payload buffer  */
    U8      u8StopByte;                 /**< Fixed = 0x0D                    */
} AyarPacket_t;

/*============================================================================
 * ERROR FIELD STRUCTURE
 * As per Error Handling Spec — 32-bit, 4-byte fields
 *===========================================================================*/

/**
 * @brief 32-bit error code decomposed into 4 layer fields.
 *
 *  Bit layout:
 *  [31:24] Miscellaneous
 *  [23:16] Application
 *  [15: 8] IC Driver
 *  [ 7: 0] Peripheral HAL
 */
typedef struct
{
    U8  u8PeripheralHAL;    /**< bits  7:0  — HAL level error code    */
    U8  u8ICDriver;         /**< bits 15:8  — IC Driver error code    */
    U8  u8Application;      /**< bits 23:16 — Application error code  */
    U8  u8Miscellaneous;    /**< bits 31:24 — Miscellaneous error code */
} ErrorField_t;

/*============================================================================
 * PING-PONG BUFFER CONTROL STRUCTURE
 *===========================================================================*/

/**
 * @brief Control block for Ping-Pong buffer management.
 *        Used by FWReceiver and ProgramManager tasks.
 */
typedef struct
{
    U8          *pu8BufA;           /**< Pointer to Buffer A             */
    U8          *pu8BufB;           /**< Pointer to Buffer B             */
    U32          u32BufSize;        /**< Size of each buffer in bytes    */
    EPingPongBuf eActiveBuf;        /**< Currently active buffer         */
    BOOL         bBufAReady;        /**< Buffer A ready for consumer     */
    BOOL         bBufBReady;        /**< Buffer B ready for consumer     */
} PingPongCtrl_t;

/*============================================================================
 * SYSTEM STATUS STRUCTURE
 * Sent to GUI in response to STATUS_REQ or as periodic heartbeat.
 * Populated by StatMonitor Task from SVC_FWMG session state.
 *===========================================================================*/

/**
 * @brief  System state enumeration.
 *         Reflects current KR260 operational state.
 */
typedef enum
{
    E_SYS_STATE_IDLE        = 0u,   /**< No active operation             */
    E_SYS_STATE_RECEIVING   = 1u,   /**< Receiving FW chunks from GUI    */
    E_SYS_STATE_STAGED      = 2u,   /**< FW fully staged to storage      */
    E_SYS_STATE_PROGRAMMING = 3u,   /**< DMA programming in progress     */
    E_SYS_STATE_COMPLETE    = 4u,   /**< Last operation completed OK     */
    E_SYS_STATE_ERROR       = 5u    /**< Error — last operation failed   */
} ESysState;

/**
 * @brief  Active peripheral bitmask flags.
 *         Used in SystemStatus_t.u8ActivePeriphs field.
 */
#define D_PERIPH_SPIA_ACTIVE            (0x01u)  /**< SPI-A initialized   */
#define D_PERIPH_SPIB_ACTIVE            (0x02u)  /**< SPI-B initialized   */
#define D_PERIPH_I2CC_ACTIVE            (0x04u)  /**< I2C initialized     */
#define D_PERIPH_PMBX_ACTIVE            (0x08u)  /**< PMBus initialized   */

/**
 * @brief  Complete system status snapshot.
 *         Sent to GUI via DAL_PACK_BuildStatusRsp()
 *         or DAL_PACK_BuildHeartbeat().
 *
 *  Wire payload layout (big-endian):
 *  [SystemState(1)][ActivePeriphs(1)][FWTotalSize(4)]
 *  [FWReceivedBytes(4)][ChunksReceived(4)][TotalChunks(4)]
 *  [ProgPercent(1)][FlashTarget(1)][LastError(4)] = 24 bytes total
 */
typedef struct
{
    ESysState   eSysState;          /**< Current system operational state    */
    U8          u8ActivePeriphs;    /**< Bitmask of initialized peripherals  */
    U32         u32FWTotalSize;     /**< Total FW binary size in bytes       */
    U32         u32FWReceivedBytes; /**< FW bytes received so far            */
    U32         u32ChunksReceived;  /**< Chunks successfully staged          */
    U32         u32TotalChunks;     /**< Total expected chunks               */
    U8          u8ProgPercent;      /**< Programming progress 0-100%         */
    U8          u8FlashTarget;      /**< Active flash target (EFlashTarget)  */
    U32         u32LastError;       /**< Last EStatus error code logged      */
} SystemStatus_t;

/** @brief SystemStatus_t wire payload size in bytes */
#define D_STATUS_PAYLOAD_SIZE           (24u)

#endif /* CPM_TYPE_H */