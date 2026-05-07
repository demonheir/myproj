/**
 ******************************************************************************
 * @file    APL_COMM.h
 * @brief   APL TCP Communication — Public Interface
 *
 * @details Wraps LWIP BSD socket API into clean project-specific functions.
 *          Manages single TCP connection lifecycle:
 *          Create → Bind → Listen → Accept → Send/Recv → Close
 *
 *          Single connection design:
 *          Only one GUI client connected at a time.
 *          On disconnect → resets connection state → waits for reconnect.
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef APL_COMM_H
#define APL_COMM_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/* LWIP includes */
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include "netif/xadapter.h"

/*============================================================================
 * PUBLIC TYPES
 *===========================================================================*/

/**
 * @brief  TCP connection state.
 */
typedef enum
{
    E_COMM_STATE_IDLE        = 0u,  /**< No active connection            */
    E_COMM_STATE_LISTENING   = 1u,  /**< Server socket bound and waiting */
    E_COMM_STATE_CONNECTED   = 2u,  /**< Client connected                */
    E_COMM_STATE_DISCONNECTED= 3u   /**< Client disconnected             */
} ECommState;

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the TCP communication module.
 *         Creates server socket, binds to LWIP_SERVER_PORT,
 *         and starts listening for incoming connections.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_APP(ERR_APP_TCP_RECV) on socket creation failure
 */
EStatus APL_COMM_Init(void);

/**
 * @brief  Blocks until a client connects.
 *         Called once after Init — waits for GUI to connect.
 *         On connection stores client socket descriptor.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on successful connection
 *                  D_ERR_APP(ERR_APP_TCP_RECV) on accept failure
 */
EStatus APL_COMM_Accept(void);

/**
 * @brief  Receives raw TCP bytes from connected GUI client.
 *         Blocks until data available or timeout.
 *         Caller provides buffer — APL_COMM fills it.
 *
 * @param  parampu8Buf       Pointer to receive buffer
 * @param  paramu32BufSize   Size of receive buffer in bytes
 * @param  paramu32BytesRcvd Pointer to store actual bytes received
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_APP(ERR_APP_TCP_RECV) on error
 *                           D_ERR_APP(ERR_INVALID_STATE) if not connected
 */
EStatus APL_COMM_Recv(      U8  *parampu8Buf,
                      const U32  paramu32BufSize,
                            U32 *paramu32BytesRcvd);

/**
 * @brief  Sends raw TCP bytes to connected GUI client.
 *         Blocks until all bytes sent or timeout.
 *
 * @param  parampu8Buf     Pointer to transmit buffer
 * @param  paramu32Len     Number of bytes to send
 * @return EStatus         ERR_STATUS_OK on success
 *                         D_ERR_APP(ERR_APP_TCP_SEND) on error
 *                         D_ERR_APP(ERR_INVALID_STATE) if not connected
 */
EStatus APL_COMM_Send(const U8  *parampu8Buf,
                      const U32  paramu32Len);

/**
 * @brief  Closes the current client connection.
 *         Resets connection state to IDLE.
 *         APL_COMM_Accept() must be called again to reconnect.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK always
 */
EStatus APL_COMM_Close(void);

/**
 * @brief  Returns current TCP connection state.
 *
 * @param  parampeState  Pointer to store current ECommState
 * @return EStatus       ERR_STATUS_OK on success
 *                       D_ERR_HAL(ERR_NULL_PTR) if pointer NULL
 */
EStatus APL_COMM_GetState(ECommState *parampeState);

#endif /* APL_COMM_H */
