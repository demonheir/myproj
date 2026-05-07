/**
 ******************************************************************************
 * @file    APL_COMM.c
 * @brief   APL TCP Communication — Implementation
 *
 * @details Implements single TCP connection management using LWIP BSD API.
 *          Pattern mirrors lwip_echo_server example — socket/bind/listen/accept
 *          replaced echo logic with clean Send/Recv APIs for CmdHandler use.
 *
 *          Single connection design:
 *          One server socket (persistent).
 *          One client socket (reset on disconnect).
 *
 * @note    No extern variables. All module state is static.
 *          Single exit point per function (Coding Standard 10.2).
 *          Const correctness applied (Coding Standard 10.1).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#include "APL_COMM.h"

/*============================================================================
 * PRIVATE CONSTANTS
 *===========================================================================*/

/** @brief Invalid socket descriptor value */
#define APL_COMM_INVALID_SD             (-1)

/** @brief Maximum bytes per single recv call */
#define APL_COMM_MAX_RECV_SIZE          (LWIP_TCP_RX_BUF_SIZE)

/** @brief Maximum bytes per single send call */
#define APL_COMM_MAX_SEND_SIZE          (LWIP_TCP_TX_BUF_SIZE)

/*============================================================================
 * PRIVATE MODULE STATE
 *===========================================================================*/

/** @brief Module initialization flag */
static BOOL        gCOMM_bInitialized  = D_FALSE;

/** @brief Server socket descriptor — persistent across connections */
static int         gCOMM_iServerSd     = APL_COMM_INVALID_SD;

/** @brief Client socket descriptor — reset on disconnect */
static int         gCOMM_iClientSd     = APL_COMM_INVALID_SD;

/** @brief Current connection state */
static ECommState  gCOMM_eState        = E_COMM_STATE_IDLE;

/*============================================================================
 * PUBLIC FUNCTION IMPLEMENTATIONS
 *===========================================================================*/

/**
 * @brief  Initializes TCP communication module.
 *         Creates server socket, binds to LWIP_SERVER_PORT, listens.
 */
EStatus APL_COMM_Init(void)
{
    EStatus             eStatus  = ERR_STATUS_OK;
    struct sockaddr_in  stAddr;
    int                 iSock    = APL_COMM_INVALID_SD;

    if (gCOMM_bInitialized == D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_ALREADY_INITIALIZED);
    }
    else
    {
        /* Create TCP socket — matches echo server pattern */
        iSock = lwip_socket(AF_INET, SOCK_STREAM, 0);

        if (iSock < 0)
        {
            eStatus = D_ERR_APP(ERR_APP_TCP_RECV);
        }
        else
        {
            /* Configure server address */
            memset(&stAddr, 0, sizeof(stAddr));
            stAddr.sin_family      = AF_INET;
            stAddr.sin_port        = htons((U16)LWIP_SERVER_PORT);
            stAddr.sin_addr.s_addr = INADDR_ANY;

            /* Bind socket to port */
            if (lwip_bind(iSock,
                          (struct sockaddr *)&stAddr,
                          sizeof(stAddr)) < 0)
            {
                lwip_close(iSock);
                eStatus = D_ERR_APP(ERR_APP_TCP_RECV);
            }
            else
            {
                /* Listen — single connection — backlog = 1 */
                if (lwip_listen(iSock, (int)LWIP_MAX_CONNECTIONS) < 0)
                {
                    lwip_close(iSock);
                    eStatus = D_ERR_APP(ERR_APP_TCP_RECV);
                }
                else
                {
                    gCOMM_iServerSd    = iSock;
                    gCOMM_eState       = E_COMM_STATE_LISTENING;
                    gCOMM_bInitialized = D_TRUE;
                }
            }
        }
    }

    return eStatus;
}

/**
 * @brief  Blocks until GUI client connects.
 */
EStatus APL_COMM_Accept(void)
{
    EStatus             eStatus    = ERR_STATUS_OK;
    struct sockaddr_in  stRemote;
    int                 iRemoteLen = (int)sizeof(stRemote);
    int                 iClientSd  = APL_COMM_INVALID_SD;

    if (gCOMM_bInitialized != D_TRUE)
    {
        eStatus = D_ERR_APP(EPRJ_NOT_INITIALIZED);
    }
    else if (gCOMM_eState != E_COMM_STATE_LISTENING &&
             gCOMM_eState != E_COMM_STATE_DISCONNECTED)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else
    {
        /* Block until client connects — matches echo server pattern */
        iClientSd = lwip_accept(gCOMM_iServerSd,
                                (struct sockaddr *)&stRemote,
                                (socklen_t *)&iRemoteLen);

        if (iClientSd < 0)
        {
            eStatus = D_ERR_APP(ERR_APP_TCP_RECV);
        }
        else
        {
            gCOMM_iClientSd = iClientSd;
            gCOMM_eState    = E_COMM_STATE_CONNECTED;
        }
    }

    return eStatus;
}

/**
 * @brief  Receives raw TCP bytes from connected GUI client.
 */
EStatus APL_COMM_Recv(      U8  *parampu8Buf,
                      const U32  paramu32BufSize,
                            U32 *paramu32BytesRcvd)
{
    EStatus eStatus = ERR_STATUS_OK;
    int     iRecvd  = 0;

    if ((parampu8Buf      == D_NULL) ||
        (paramu32BytesRcvd == D_NULL))
    {
        eStatus = D_ERR_APP(EPRJ_NULL_PTR);
    }
    else if (gCOMM_eState != E_COMM_STATE_CONNECTED)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else if (paramu32BufSize == 0u)
    {
        eStatus = D_ERR_APP(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /* Block until data arrives — LWIP BSD read */
        iRecvd = lwip_read(gCOMM_iClientSd,
                           parampu8Buf,
                           (size_t)paramu32BufSize);

        if (iRecvd < 0)
        {
            /* Socket error */
            gCOMM_eState = E_COMM_STATE_DISCONNECTED;
            eStatus      = D_ERR_APP(ERR_APP_TCP_RECV);
        }
        else if (iRecvd == 0)
        {
            /* Client disconnected gracefully */
            gCOMM_eState = E_COMM_STATE_DISCONNECTED;
            eStatus      = D_ERR_APP(ERR_APP_TCP_RECV);
        }
        else
        {
            *paramu32BytesRcvd = (U32)iRecvd;
        }
    }

    return eStatus;
}

/**
 * @brief  Sends raw TCP bytes to connected GUI client.
 */
EStatus APL_COMM_Send(const U8  *parampu8Buf,
                      const U32  paramu32Len)
{
    EStatus eStatus  = ERR_STATUS_OK;
    int     iWritten = 0;

    if (parampu8Buf == D_NULL)
    {
        eStatus = D_ERR_APP(EPRJ_NULL_PTR);
    }
    else if (gCOMM_eState != E_COMM_STATE_CONNECTED)
    {
        eStatus = D_ERR_APP(EPRJ_INVALID_STATE);
    }
    else if (paramu32Len == 0u)
    {
        eStatus = D_ERR_APP(EPRJ_OUT_OF_BOUNDS);
    }
    else
    {
        /* Send all bytes — LWIP BSD write */
        iWritten = lwip_write(gCOMM_iClientSd,
                              parampu8Buf,
                              (size_t)paramu32Len);

        if (iWritten < 0)
        {
            gCOMM_eState = E_COMM_STATE_DISCONNECTED;
            eStatus      = D_ERR_APP(ERR_APP_TCP_SEND);
        }
        else if ((U32)iWritten != paramu32Len)
        {
            /* Partial send — treat as error */
            eStatus = D_ERR_APP(ERR_APP_TCP_SEND);
        }
        else
        {
            /* All bytes sent successfully */
        }
    }

    return eStatus;
}

/**
 * @brief  Closes current client connection.
 */
EStatus APL_COMM_Close(void)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (gCOMM_iClientSd != APL_COMM_INVALID_SD)
    {
        lwip_close(gCOMM_iClientSd);
        gCOMM_iClientSd = APL_COMM_INVALID_SD;
    }

    gCOMM_eState = E_COMM_STATE_DISCONNECTED;

    return eStatus;
}

/**
 * @brief  Returns current TCP connection state.
 */
EStatus APL_COMM_GetState(ECommState *parampeState)
{
    EStatus eStatus = ERR_STATUS_OK;

    if (parampeState == D_NULL)
    {
        eStatus = D_ERR_HAL(EPRJ_NULL_PTR);
    }
    else
    {
        *parampeState = gCOMM_eState;
    }

    return eStatus;
}
