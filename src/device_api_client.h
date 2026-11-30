#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>

/**
 * @file device_api_client.h
 * @brief Device API requests sent over one persistent keep-alive connection.
 *
 * Page uploads, book identification and preview frames all target the same
 * host and never run concurrently, so they share one TLS socket. Keeping that
 * socket alive removes the DNS, TCP and TLS handshake cost from every request.
 */

/**
 * @brief Opens the shared device API connection when it is not already open.
 *
 * @return True when the connection is ready.
 */
bool prepareDeviceApiConnection();

/** @brief Closes the shared device API connection. */
void closeDeviceApiConnection();

/**
 * @brief Uploads one confirmed page-turn event.
 *
 * The request body matches DevicePageTurningRequest exactly: the server rejects
 * extra fields, so no client-side event identifier is sent.
 *
 * @param jpegData JPEG bytes to upload.
 * @param jpegLength JPEG byte count.
 * @param bookIdentifier Current book identifier.
 * @return True when the server accepted the event with a 2xx status.
 */
bool uploadPageTurningEvent(const uint8_t *jpegData, size_t jpegLength,
                            const String &bookIdentifier);

/**
 * @brief Uploads a cover image and parses the identified book identifier.
 *
 * @param jpegData JPEG bytes to upload.
 * @param jpegLength JPEG byte count.
 * @param bookIdentifier Output identifier returned by the server.
 * @return True when the server identified the book.
 */
bool identifyBookCover(const uint8_t *jpegData, size_t jpegLength,
                       String &bookIdentifier);

/**
 * @brief Uploads one preview stream frame.
 *
 * @param jpegData JPEG bytes to upload.
 * @param jpegLength JPEG byte count.
 * @return True when the request and response completed.
 */
bool sendPagePreviewFrame(const uint8_t *jpegData, size_t jpegLength);
