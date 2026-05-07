/**
 ******************************************************************************
 * @file    CPM_CONF.h
 * @brief   System Configuration Constants — Project Wide
 *
 * @details Defines all hardware base addresses, peripheral configuration,
 *          FreeRTOS task configuration, LWIP configuration, and
 *          system-level constants for the KR260 PS side.
 *
 *          This is the SINGLE INCLUDE header for all other layers.
 *          Including CPM_CONF.h provides access to:
 *          → CPM_UTIL.h  (utility macros)
 *          → CPM_TYPE.h  (type definitions)
 *          → CPM_MACR.h  (project macros)
 *          → CPM_CONF.h  (hardware configuration)
 *
 * @note    NO function prototypes.
 *          NO layer logic.
 *          NO extern variables.
 *          Constants follow ALL_CAPS naming (Coding Standard Section 2.3).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef CPM_CONF_H
#define CPM_CONF_H

#include "CPM_MACR.h"

/*============================================================================
 * AXI BASE ADDRESSES — PL CUSTOM IP CORES
 * Assigned during Vivado PL design — update if PL address map changes
 *===========================================================================*/

/** @brief AXI Base Address — PL Custom SPI-A IP (PMOD1) */
#define SPI_A_AXI_BASE_ADDR             (0x40000000ul)

/** @brief AXI Base Address — PL Custom SPI-B IP (PMOD2) */
#define SPI_B_AXI_BASE_ADDR             (0x40010000ul)

/** @brief AXI Base Address — PL Custom I2C IP (PMOD3) */
#define I2C_AXI_BASE_ADDR               (0x40020000ul)

/** @brief AXI Base Address — PL Custom PMBus IP (PMOD4) */
#define PMBUS_AXI_BASE_ADDR             (0x40030000ul)

/** @brief AXI Base Address — AXI DMA IP */
#define DMA_AXI_BASE_ADDR               (0x40040000ul)

/*============================================================================
 * AXI REGISTER OFFSETS — COMMON TO ALL PL IP CORES
 * Update per actual PL IP register map
 *===========================================================================*/

/** @brief AXI Register Offset — Control Register */
#define AXI_REG_CTRL_OFFSET             (0x00ul)

/** @brief AXI Register Offset — Status Register */
#define AXI_REG_STATUS_OFFSET           (0x04ul)

/** @brief AXI Register Offset — Data Register */
#define AXI_REG_DATA_OFFSET             (0x08ul)

/** @brief AXI Register Offset — Address Register */
#define AXI_REG_ADDR_OFFSET             (0x0Cul)

/*============================================================================
 * DDR4 MEMORY MAP — BUFFER REGIONS
 * Defined here to match the Linker Script memory regions.
 * Must be kept in sync with the linker script DDR4 layout.
 *===========================================================================*/

/** @brief DDR4 Base Address — Start of Ping-Pong Reception Buffer A */
#define DDR4_RXBUF_A_BASE_ADDR          (0x10000000ul)

/** @brief DDR4 Base Address — Start of Ping-Pong Reception Buffer B */
#define DDR4_RXBUF_B_BASE_ADDR          (0x10001000ul)   /* +4KB from A */

/** @brief DDR4 Base Address — Start of DMA Ping-Pong Buffer A */
#define DDR4_DMABUF_A_BASE_ADDR         (0x10010000ul)

/** @brief DDR4 Base Address — Start of DMA Ping-Pong Buffer B */
#define DDR4_DMABUF_B_BASE_ADDR         (0x10020000ul)   /* +64KB from A */

/** @brief DDR4 Base Address — FW Staging Area (for direct DDR4 staging) */
#define DDR4_FW_STAGE_BASE_ADDR         (0x10100000ul)

/** @brief DDR4 FW Staging Area Size (32MB max FW size) */
#define DDR4_FW_STAGE_SIZE              (D_MAX_FW_SIZE)

/*============================================================================
 * eMMC CONFIGURATION
 *===========================================================================*/

/** @brief eMMC total size in bytes (16GB) */
#define EMMC_TOTAL_SIZE                 (17179869184ul)

/** @brief eMMC FW staging partition start offset */
#define EMMC_FW_STAGE_OFFSET            (0x00100000ul)

/** @brief eMMC FW staging partition size (64MB — supports 2x 32MB images) */
#define EMMC_FW_STAGE_SIZE              (67108864ul)

/** @brief eMMC page size for write alignment */
#define EMMC_PAGE_SIZE                  (4096u)

/*============================================================================
 * PERIPHERAL CONFIGURATION — SPI-A / SPI-B
 *===========================================================================*/

/** @brief SPI clock frequency in Hz */
#define SPI_CLK_FREQ_HZ                 (1000000ul)     /* 1 MHz */

/** @brief SPI max register address */
#define SPI_MAX_REG_ADDR                (0xFFu)

/** @brief SPI transfer timeout in milliseconds */
#define SPI_TIMEOUT_MS                  (100u)

/*============================================================================
 * PERIPHERAL CONFIGURATION — I2C
 *===========================================================================*/

/** @brief I2C clock frequency in Hz (Standard mode) */
#define I2C_CLK_FREQ_HZ                 (100000ul)      /* 100 KHz */

/** @brief I2C ADP5589 device address (7-bit) */
#define I2C_ADP5589_DEV_ADDR            (0x34u)

/** @brief I2C max register address */
#define I2C_MAX_REG_ADDR                (0xFFu)

/** @brief I2C transfer timeout in milliseconds */
#define I2C_TIMEOUT_MS                  (100u)

/*============================================================================
 * PERIPHERAL CONFIGURATION — PMBus
 *===========================================================================*/

/** @brief PMBus clock frequency in Hz */
#define PMBUS_CLK_FREQ_HZ               (100000ul)      /* 100 KHz */

/** @brief PMBus TPS546E25 device address (7-bit) */
#define PMBUS_TPS546E25_DEV_ADDR        (0x20u)

/** @brief PMBus max command code */
#define PMBUS_MAX_CMD_CODE              (0xFFu)

/** @brief PMBus transfer timeout in milliseconds */
#define PMBUS_TIMEOUT_MS                (200u)

/*============================================================================
 * FREERTOS TASK CONFIGURATION
 *===========================================================================*/

/** @brief FreeRTOS tick rate in Hz */
#define FREERTOS_TICK_RATE_HZ           (1000u)

/** @brief Task stack size — Command Handler Task (in words) */
#define TASK_CMD_HANDLER_STACK_SIZE     (2048u)

/** @brief Task stack size — FW Receiver Task (in words) */
#define TASK_FW_RECEIVER_STACK_SIZE     (2048u)

/** @brief Task stack size — Storage Writer Task (in words) */
#define TASK_STORAGE_WRITER_STACK_SIZE  (1024u)

/** @brief Task stack size — Program Manager Task (in words) */
#define TASK_PROG_MANAGER_STACK_SIZE    (2048u)

/** @brief Task stack size — Status Monitor Task (in words) */
#define TASK_STATUS_MONITOR_STACK_SIZE  (1024u)

/** @brief Task priority — Command Handler (highest application priority) */
#define TASK_CMD_HANDLER_PRIORITY       (4u)

/** @brief Task priority — FW Receiver */
#define TASK_FW_RECEIVER_PRIORITY       (3u)

/** @brief Task priority — Storage Writer */
#define TASK_STORAGE_WRITER_PRIORITY    (2u)

/** @brief Task priority — Program Manager */
#define TASK_PROG_MANAGER_PRIORITY      (3u)

/** @brief Task priority — Status Monitor (lowest priority) */
#define TASK_STATUS_MONITOR_PRIORITY    (1u)

/*============================================================================
 * LWIP CONFIGURATION
 *===========================================================================*/

/** @brief KR260 TCP server port number */
#define LWIP_SERVER_PORT                (7000u)

/** @brief Maximum number of simultaneous TCP connections */
#define LWIP_MAX_CONNECTIONS            (1u)

/** @brief TCP receive buffer size in bytes */
#define LWIP_TCP_RX_BUF_SIZE            (8192u)

/** @brief TCP transmit buffer size in bytes */
#define LWIP_TCP_TX_BUF_SIZE            (8192u)

/*============================================================================
 * SYSTEM GENERAL CONFIGURATION
 *===========================================================================*/

/** @brief Cache line size for A53 — used for DMA buffer alignment */
#define CACHE_LINE_SIZE                 (64u)

/** @brief DMA burst alignment size */
#define DMA_BURST_ALIGN_SIZE            (4096u)

#endif /* CPM_CONF_H */