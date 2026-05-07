/**
 ******************************************************************************
 * @file    CPM_UTIL.h
 * @brief   Common Utility Macros — Project Wide
 *
 * @details Provides utility macros used across all layers.
 *          No dependencies on any other CPM or project file.
 *          This file is the lowest level of the CPM layer.
 *
 * @note    NO function prototypes.
 *          NO layer logic.
 *          NO extern variables.
 *          Macros follow D_NAME convention (MISRA / Coding Standard).
 *
 * @version 1.0.0
 * @date    2026-04-29
 ******************************************************************************
 */

#ifndef CPM_UTIL_H
#define CPM_UTIL_H

/*============================================================================
 * NULL DEFINITIONS
 *===========================================================================*/

/** @brief Standard NULL pointer definition */
#define D_NULL                          ((void *)0u)

/** @brief NULL for function pointers */
#define D_NULL_FUNC                     (0u)

/*============================================================================
 * BOOLEAN DEFINITIONS
 *===========================================================================*/

/** @brief Boolean FALSE definition */
#define D_FALSE                         (0u)

/** @brief Boolean TRUE definition */
#define D_TRUE                          (1u)

/*============================================================================
 * UTILITY MACROS
 *===========================================================================*/

/**
 * @brief Returns the minimum of two values.
 * @param A First value
 * @param B Second value
 */
#define D_MIN(A, B)                     (((A) < (B)) ? (A) : (B))

/**
 * @brief Returns the maximum of two values.
 * @param A First value
 * @param B Second value
 */
#define D_MAX(A, B)                     (((A) > (B)) ? (A) : (B))

/**
 * @brief Returns the number of elements in a static array.
 * @param ARR Array name (must be a statically declared array)
 */
#define D_ARRAY_SIZE(ARR)               (sizeof(ARR) / sizeof((ARR)[0u]))

/**
 * @brief Aligns a value UP to the nearest alignment boundary.
 * @param VAL  Value to align
 * @param ALIGN Alignment boundary (must be power of 2)
 */
#define D_ALIGN_UP(VAL, ALIGN)          (((VAL) + ((ALIGN) - 1u)) & ~((ALIGN) - 1u))

/**
 * @brief Aligns a value DOWN to the nearest alignment boundary.
 * @param VAL  Value to align
 * @param ALIGN Alignment boundary (must be power of 2)
 */
#define D_ALIGN_DOWN(VAL, ALIGN)        ((VAL) & ~((ALIGN) - 1u))

/**
 * @brief Checks if a value is aligned to the given boundary.
 * @param VAL  Value to check
 * @param ALIGN Alignment boundary (must be power of 2)
 */
#define D_IS_ALIGNED(VAL, ALIGN)        (((VAL) & ((ALIGN) - 1u)) == 0u)

/*============================================================================
 * BIT MANIPULATION MACROS
 *===========================================================================*/

/**
 * @brief Sets a specific bit in a register value.
 * @param REG  Register value
 * @param BIT  Bit position (0-based)
 */
#define D_BIT_SET(REG, BIT)             ((REG) |=  (1u << (BIT)))

/**
 * @brief Clears a specific bit in a register value.
 * @param REG  Register value
 * @param BIT  Bit position (0-based)
 */
#define D_BIT_CLR(REG, BIT)             ((REG) &= ~(1u << (BIT)))

/**
 * @brief Reads a specific bit from a register value.
 * @param REG  Register value
 * @param BIT  Bit position (0-based)
 */
#define D_BIT_READ(REG, BIT)            (((REG) >> (BIT)) & 1u)

/**
 * @brief Toggles a specific bit in a register value.
 * @param REG  Register value
 * @param BIT  Bit position (0-based)
 */
#define D_BIT_TOGGLE(REG, BIT)          ((REG) ^=  (1u << (BIT)))

/**
 * @brief Creates a bitmask for a specific bit position.
 * @param BIT  Bit position (0-based)
 */
#define D_BIT_MASK(BIT)                 (1u << (BIT))

/*============================================================================
 * BYTE EXTRACTION MACROS
 *===========================================================================*/

/** @brief Extracts byte 0 (bits 0-7) from a 32-bit value */
#define D_BYTE0(VAL)                    ((VAL) & 0xFFu)

/** @brief Extracts byte 1 (bits 8-15) from a 32-bit value */
#define D_BYTE1(VAL)                    (((VAL) >> 8u)  & 0xFFu)

/** @brief Extracts byte 2 (bits 16-23) from a 32-bit value */
#define D_BYTE2(VAL)                    (((VAL) >> 16u) & 0xFFu)

/** @brief Extracts byte 3 (bits 24-31) from a 32-bit value */
#define D_BYTE3(VAL)                    (((VAL) >> 24u) & 0xFFu)

/**
 * @brief Assembles 4 bytes into a 32-bit value.
 * @param B3 Most significant byte
 * @param B2 Second byte
 * @param B1 Third byte
 * @param B0 Least significant byte
 */
#define D_BYTES_TO_U32(B3, B2, B1, B0) \
    (((unsigned long)(B3) << 24u) |     \
     ((unsigned long)(B2) << 16u) |     \
     ((unsigned long)(B1) <<  8u) |     \
     ((unsigned long)(B0)))

/*============================================================================
 * UNUSED PARAMETER MACRO
 *===========================================================================*/

/**
 * @brief Suppresses unused parameter compiler warning.
 * @param X  Unused parameter name
 */
#define D_UNUSED(X)                     ((void)(X))

#endif /* CPM_UTIL_H */