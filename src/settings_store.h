#pragma once

#include <Arduino.h>

/**
 * @file settings_store.h
 * @brief Persistent device settings backed by the ESP32 preferences store.
 */

/**
 * @brief Loads Wi-Fi credentials and the current book identifier into DeviceState.
 *
 * @return True when every read completed successfully.
 */
bool loadStoredSettings();

/**
 * @brief Persists new Wi-Fi credentials and updates the shared device state.
 *
 * @param networkName Wi-Fi network name to store.
 * @param networkPassword Wi-Fi password to store.
 * @return True when both values were written completely.
 */
bool saveNetworkCredentials(const String &networkName,
                            const String &networkPassword);

/**
 * @brief Persists the current book identifier and updates the shared device state.
 *
 * @param bookIdentifier Book identifier returned by the server.
 * @return True when the value was written completely.
 */
bool saveBookIdentifier(const String &bookIdentifier);
