#pragma once

#include <Arduino.h>

/**
 * @file network_endpoints.h
 * @brief Server paths and shared authentication headers.
 */
namespace network_endpoints {

/**
 * @brief Builds the device heartbeat path.
 *
 * @return Request path for POST /api/v1/devices/{device_id}/statuses.
 */
String deviceStatusPath();

/**
 * @brief Builds the confirmed page-turn path.
 *
 * @return Request path for POST /api/v1/devices/{device_id}/page-turning.
 */
String pageTurningPath();

/**
 * @brief Builds the preview frame path.
 *
 * @return Request path for POST /api/v1/devices/{device_id}/page.
 */
String pagePreviewPath();

/**
 * @brief Builds the book identification path.
 *
 * @return Request path for POST /api/v1/devices/{device_id}/book-swap.
 */
String bookSwapPath();

/**
 * @brief Builds optional device authentication header lines.
 *
 * @return Header line ending in CRLF, or an empty string when no token is set.
 */
String authenticationHeaders();

}  // namespace network_endpoints
