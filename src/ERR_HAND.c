/**
 ******************************************************************************
 * @file    ERR_HAND.c
 * @brief   Error Handler — Implementation
 *
 * @details Implements error logging to eMMC NVM, error reporting to
 *          Python GUI over TCP/IP, and error code decoding.
 *
 *          Logging format stored in eMMC:
 *          [EStatus(4B)][LineNum(4B)][FileName(64B)] = 72 bytes per entry
 *
 * @note    No extern variables.
 *          All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "ERR_HAND.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Maximum file name length stored per log entry */
#define ERR_MAX_FILENAME_LEN            (64u)

/** @brief Maximum number of error log entries in NVM */
#define ERR_MAX_LOG_ENTRIES             (256u)

/** @brief Size of one error log entry in bytes
 *         EStatus(4) + LineNum(4) + FileName(64) = 72 bytes */
#define ERR_LOG_ENTRY_SIZE              (72u)

/** @brief eMMC offset reserved for error log storage
 *         Placed after FW staging area */
#define ERR_NVM_LOG_BASE_OFFSET         (0x05000000ul)

/** @brief Error report packet interface code */
#define ERR_REPORT_IFACE_CODE           "SYS"

/** @brief Error report command code */
#define ERR_REPORT_CMD_CODE             (0xFFu)

/*============================================================================
 * PRIVATE TYPES
 *===========================================================================*/

/**
 * @brief Single error log entry stored in NVM.
 */
typedef struct
{
    EStatus  eStatus;                           /**< Full 32-bit error code      */
    U32      u32LineNum;                        /**< Source line number           */
    U8       au8FileName[ERR_MAX_FILENAME_LEN]; /**< Source file name string      */
} ErrLogEntry_t;

/**
 * @brief Error handler module state.
 */
typedef struct
{
    BOOL    bInitialized;       /**< Module initialization flag   */
    U32     u32LogIndex;        /**< Current NVM log write index  */
    U32     u32TotalErrors;     /**< Total errors logged lifetime */
} ErrHandState_t;

/*============================================================================
 * PRIVATE MODULE STATE
 * All module state is static — no extern (Coding Standard 4.1)
 *===========================================================================*/

static ErrHandState_t gstErrHandState =
{
    D_FALSE,    /* bInitialized  */
    0u,         /* u32LogIndex   */
    0u          /* u32TotalErrors*/
};

/*============================================================================
 * PRIVATE FUNCTION PROTOTYPES
 *===========================================================================*/

static EStatus ERR_HAND_WriteToNVM(const ErrLogEntry_t *parampcstEntry);
static EStatus ERR_HAND_BuildReportPacket(const EStatus  paramStatus,
                                          const U8       paramu8SeqNum,
                                          U8            *parampu8Buf,
                                          U32           *paramu32Len);
static void    ERR_HAND_CopyFileName(U8        *parampu8Dst,
                                     const U8  *parampu8Src,
                                     U32        paramu32MaxLen);

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes the error handler module.
 */
EStatus ERR_HAND_Init(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gstErrHandState.bInitialized == D_TRUE)
    {
        eStatus = D_ERR_MISC(ERR_MISC_UNKNOWN);
    }
    else
    {
        gstErrHandState.bInitialized  = D_TRUE;
        gstErrHandState.u32LogIndex   = 0u;
        gstErrHandState.u32TotalErrors = 0u;
    }

    return eStatus;
}

/**
 * @brief  Logs an error code to non-volatile memory (eMMC).
 */
EStatus ERR_HAND_Log(const EStatus   paramStatus,
                     const U8       *parampu8File,
                     const U32       paramu32Line)
{
    EStatus        eStatus    = ERR_STATUS_OK;
    ErrLogEntry_t  stEntry;

    /* Validate parameters */
    if (parampu8File == D_NULL)
    {
        eStatus = D_ERR_MISC(EPRJ_NULL_PTR);
    }
    else if (gstErrHandState.bInitialized != D_TRUE)
    {
        eStatus = D_ERR_MISC(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /* Build log entry */
        stEntry.eStatus     = paramStatus;
        stEntry.u32LineNum  = paramu32Line;

        ERR_HAND_CopyFileName(stEntry.au8FileName,
                              parampu8File,
                              ERR_MAX_FILENAME_LEN);

        /* Write to NVM */
        eStatus = ERR_HAND_WriteToNVM(&stEntry);

        if (D_IS_OK(eStatus))
        {
            /* Advance log index — wrap around at max entries */
            gstErrHandState.u32LogIndex =
                (gstErrHandState.u32LogIndex + 1u) % ERR_MAX_LOG_ENTRIES;

            gstErrHandState.u32TotalErrors++;
        }
        else
        {
            eStatus = D_ERR_MISC(ERR_MISC_NVM_LOG_FAIL);
        }
    }

    return eStatus;
}

/**
 * @brief  Reports an error by logging to NVM.
 *         TCP transmission to GUI is NOT done here.
 *         ERR layer must NOT call APL_COMM_Send directly —
 *         that would violate the CmdHandler TCP ownership rule.
 *
 *         TCP error reporting is handled at APL layer:
 *         D_ERR_LOG_REPORT() macro called from CmdHandler context
 *         which logs AND signals CmdHandler to send via TCP.
 *
 *         This function only handles NVM storage of the error.
 */
EStatus ERR_HAND_Report(const EStatus   paramStatus,
                        const U8        paramu8SeqNum)
{
    EStatus eStatus = ERR_STATUS_OK;

    D_UNUSED(paramu8SeqNum);

    if (gstErrHandState.bInitialized != D_TRUE)
    {
        eStatus = D_ERR_MISC(EPRJ_NOT_INITIALIZED);
    }
    else
    {
        /*
         * Log error to NVM only.
         * TCP send responsibility belongs to CmdHandler task.
         * APL layer calls DAL_PACK_BuildNACK() + APL_COMM_Send()
         * directly from CmdHandler context after D_ERR_LOG().
         */
        eStatus = ERR_HAND_Log(paramStatus,
                               (const U8 *)__FILE__,
                               (U32)__LINE__);
    }

    return eStatus;
}

/**
 * @brief  Decodes a full 32-bit EStatus into individual layer fields.
 */
EStatus ERR_HAND_Decode(const EStatus   paramStatus,
                        ErrorField_t   *parampstField)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampstField == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        parampstField->u8PeripheralHAL  = D_ERR_GET_HAL(paramStatus);
        parampstField->u8ICDriver       = D_ERR_GET_DRV(paramStatus);
        parampstField->u8Application    = D_ERR_GET_APP(paramStatus);
        parampstField->u8Miscellaneous  = D_ERR_GET_MISC(paramStatus);
    }

    return eStatus;
}

/*============================================================================
 * PRIVATE FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Writes a log entry to eMMC NVM at the current log index offset.
 */
static EStatus ERR_HAND_WriteToNVM(const ErrLogEntry_t *parampcstEntry)
{
    EStatus eStatus     = ERR_STATUS_OK;
    U32     u32Offset   = 0u;

    if (parampcstEntry == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Calculate NVM write offset for current log index */
        u32Offset = ERR_NVM_LOG_BASE_OFFSET +
                    (gstErrHandState.u32LogIndex * ERR_LOG_ENTRY_SIZE);

        /*
         * HAL eMMC write call.
         * HAL_EMMC_Write() will be implemented in HAL layer.
         * Placeholder kept intentionally for build verification.
         * Replace with actual HAL_EMMC_Write() call during HAL integration.
         *
         * eStatus = HAL_EMMC_Write(u32Offset,
         *                          (U8 *)parampcstEntry,
         *                          ERR_LOG_ENTRY_SIZE);
         */
        D_UNUSED(u32Offset);
    }

    return eStatus;
}

/**
 * @brief  Builds an Ayar Protocol error report packet into the output buffer.
 */
static EStatus ERR_HAND_BuildReportPacket(const EStatus   paramStatus,
                                          const U8        paramu8SeqNum,
                                          U8             *parampu8Buf,
                                          U32            *paramu32Len)
{
    EStatus eStatus = ERR_STATUS_OK;
    U32     u32Idx  = 0u;
    U8      u8Xor   = 0u;

    if ((parampu8Buf == D_NULL) || (paramu32Len == D_NULL))
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        /* Word 1 — Start Byte + Interface Code "SYS" */
        parampu8Buf[u32Idx] = D_PACKET_START_BYTE;
        u32Idx++;
        parampu8Buf[u32Idx] = (U8)'S';
        u32Idx++;
        parampu8Buf[u32Idx] = (U8)'Y';
        u32Idx++;
        parampu8Buf[u32Idx] = (U8)'S';
        u32Idx++;

        /* Word 2 — Protocol Version + Command + SeqNum + Checksum(placeholder) */
        parampu8Buf[u32Idx] = D_PROTOCOL_VERSION;
        u32Idx++;
        parampu8Buf[u32Idx] = ERR_REPORT_CMD_CODE;
        u32Idx++;
        parampu8Buf[u32Idx] = paramu8SeqNum;
        u32Idx++;
        parampu8Buf[u32Idx] = 0u;          /* Checksum — filled below */
        u32Idx++;

        /* Word 3 — Packet Length = 4 bytes (EStatus) */
        parampu8Buf[u32Idx] = D_BYTE3(4u);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE2(4u);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE1(4u);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE0(4u);
        u32Idx++;

        /* Data — EStatus 4 bytes big-endian */
        parampu8Buf[u32Idx] = D_BYTE3(paramStatus);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE2(paramStatus);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE1(paramStatus);
        u32Idx++;
        parampu8Buf[u32Idx] = D_BYTE0(paramStatus);
        u32Idx++;

        /* Stop Byte */
        parampu8Buf[u32Idx] = D_PACKET_STOP_BYTE;
        u32Idx++;

        /* Calculate XOR checksum — excludes start byte, stop byte, checksum */
        u8Xor = parampu8Buf[1u];    /* Interface Code byte 0 */
        u8Xor ^= parampu8Buf[2u];   /* Interface Code byte 1 */
        u8Xor ^= parampu8Buf[3u];   /* Interface Code byte 2 */
        u8Xor ^= parampu8Buf[4u];   /* Protocol Version      */
        u8Xor ^= parampu8Buf[5u];   /* Command               */
        u8Xor ^= parampu8Buf[6u];   /* Sequence Number       */

        /* Fill checksum byte at index 7 */
        parampu8Buf[7u] = u8Xor;

        *paramu32Len = u32Idx;
    }

    return eStatus;
}

/**
 * @brief  Copies file name string into log entry — bounded copy.
 *         Ensures no buffer overflow regardless of source length.
 */
static void ERR_HAND_CopyFileName(U8        *parampu8Dst,
                                  const U8  *parampu8Src,
                                  U32        paramu32MaxLen)
{
    U32 u32Idx = 0u;

    if ((parampu8Dst != D_NULL) && (parampu8Src != D_NULL) && (paramu32MaxLen > 0u))
    {
        while ((u32Idx < (paramu32MaxLen - 1u)) && (parampu8Src[u32Idx] != (U8)'\0'))
        {
            parampu8Dst[u32Idx] = parampu8Src[u32Idx];
            u32Idx++;
        }
        parampu8Dst[u32Idx] = (U8)'\0';
    }
}