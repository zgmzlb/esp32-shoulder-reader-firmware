#pragma once

#include <Arduino.h>

/**
 * @file ble_service.h
 * @brief BLE identity, Wi-Fi configuration and book-control service.
 */

/**
 * @brief Creates the BLE server, characteristics and advertising data.
 *
 * Call this once during startup, before Wi-Fi starts, because this ESP32-S3
 * BLE stack must initialize its controller first for coexistence.
 */
void startBleIdentity();

/**
 * @brief Publishes one status notification to the connected BLE client.
 *
 * @param status Internal status token such as WIFI_CONNECTED.
 */
void notifyBleStatus(const String &status);

/**
 * @brief Executes Wi-Fi configuration and book-change requests.
 *
 * BLE callbacks only set pending flags; the main loop calls this function to
 * perform the blocking work outside the BLE event context.
 */
void handleBleRequests();
