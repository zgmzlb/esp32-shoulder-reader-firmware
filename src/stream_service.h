#pragma once

/**
 * @file stream_service.h
 * @brief Diagnostic preview stream that uploads monitor frames continuously.
 */

/**
 * @brief Switches to the preview resolution and starts the preview stream.
 *
 * @return True when the stream was started.
 */
bool startStreaming();

/** @brief Stops the preview stream and returns to the monitor resolution. */
void stopStreaming();

/**
 * @brief Sends the next preview frame when the stream interval has elapsed.
 *
 * This function returns immediately when streaming is disabled or the next
 * request is not due yet, so it never busy-waits inside the main loop.
 */
void processStreaming();
