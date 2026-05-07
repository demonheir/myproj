/**
 ******************************************************************************
 * @file    HAL_DMAX.h
 * @brief   HAL DMA — Public Interface
 *
 * @details Exposes public API for AXI DMA channel configuration,
 *          transfer triggering and completion status.
 *          Supports single channel (PMOD1 or PMOD2) and
 *          dual channel simultaneous (PMOD1 + PMOD2) transfers.
 *
 * @note    No extern variables.
 *          All functions return EStatus.
 *          Depends on CPM_CONF.h and ERR_HAND.h only.
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef HAL_DMAX_H
#define HAL_DMAX_H

#include "CPM_CONF.h"
#include "ERR_HAND.h"

/*============================================================================
 * PUBLIC FUNCTION PROTOTYPES
 *===========================================================================*/

/**
 * @brief  Initializes the AXI DMA controller.
 *         Configures both channels to known idle state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_DMAX_Init(void);

/**
 * @brief  Triggers a DMA transfer on a single channel.
 *         Source buffer must be cache-aligned and fully filled
 *         before calling this function.
 *
 * @param  parameCh          DMA channel to use (E_DMA_CH1 or E_DMA_CH2)
 * @param  parampu8SrcBuf    Pointer to source buffer in DDR4
 * @param  paramu32Len       Number of bytes to transfer
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu8SrcBuf is NULL
 *                           D_ERR_HAL(ERR_HAL_DMA_BUSY) if channel busy
 *                           D_ERR_HAL(ERR_OUT_OF_BOUNDS) if len invalid
 */
EStatus HAL_DMAX_TriggerTransfer(const EDmaChannel  parameCh,
                                       U8          *parampu8SrcBuf,
                                 const U32          paramu32Len);

/**
 * @brief  Triggers simultaneous DMA transfers on both CH1 and CH2.
 *         Both channels read from the same source buffer address.
 *         Used for dual PMOD1 + PMOD2 simultaneous programming.
 *
 * @param  parampu8SrcBuf    Pointer to source buffer (same for both channels)
 * @param  paramu32Len       Number of bytes to transfer on each channel
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu8SrcBuf is NULL
 *                           D_ERR_HAL(ERR_HAL_DMA_BUSY) if either channel busy
 */
EStatus HAL_DMAX_TriggerDualTransfer(U8        *parampu8SrcBuf,
                                     const U32  paramu32Len);

/**
 * @brief  Polls and waits for a DMA channel transfer to complete.
 *
 * @param  parameCh     DMA channel to wait on
 * @return EStatus      ERR_STATUS_OK on success
 *                      D_ERR_HAL(ERR_HAL_DMA_TIMEOUT) on timeout
 *                      D_ERR_HAL(ERR_HAL_DMA_ERROR) on DMA error
 */
EStatus HAL_DMAX_WaitComplete(const EDmaChannel parameCh);

/**
 * @brief  Waits for both DMA channels to complete.
 *         Used after HAL_DMAX_TriggerDualTransfer.
 *         Buffer swap must not happen until this returns OK.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK when both channels complete
 *                  D_ERR_HAL(ERR_HAL_DMA_TIMEOUT) if either times out
 *                  D_ERR_HAL(ERR_HAL_DMA_ERROR) if either reports error
 */
EStatus HAL_DMAX_WaitBothComplete(void);

/**
 * @brief  Returns the current status of a DMA channel.
 *
 * @param  parameCh          DMA channel to query
 * @param  parampu32Status   Pointer to store channel status
 * @return EStatus           ERR_STATUS_OK on success
 *                           D_ERR_HAL(ERR_NULL_PTR) if parampu32Status is NULL
 */
EStatus HAL_DMAX_GetStatus(const EDmaChannel  parameCh,
                                 U32         *parampu32Status);

/**
 * @brief  Resets both DMA channels to idle state.
 *
 * @param  void
 * @return EStatus  ERR_STATUS_OK on success
 *                  D_ERR_HAL(ERR_HAL_AXI_ERROR) on failure
 */
EStatus HAL_DMAX_Reset(void);

#endif /* HAL_DMAX_H */