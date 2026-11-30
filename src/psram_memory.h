#pragma once

#include <stddef.h>

/**
 * @file psram_memory.h
 * @brief PSRAM allocation helper for large image buffers.
 */

/**
 * @brief Allocates a byte buffer from PSRAM.
 *
 * @param byteCount Number of bytes to allocate.
 * @return Pointer to the buffer, or nullptr when PSRAM is unavailable or full.
 */
void *allocatePsram(size_t byteCount);
