#pragma once

#include <stdint.h>

#include "application_config.h"

/**
 * @file wifi_service.h
 * @brief Wi-Fi association management shared by the network services.
 */

/**
 * @brief Installs the Wi-Fi event handlers and disables persistent Wi-Fi state.
 *
 * Call this once during startup before the first association attempt.
 */
void beginWifiManagement();

/**
 * @brief Ensures the station is associated with the configured access point.
 *
 * @param timeoutMilliseconds Maximum time to wait for an association.
 * @return True when the station is associated.
 */
bool connectToWifi(
    uint32_t timeoutMilliseconds =
        application_config::WIFI_CONNECT_TIMEOUT_MILLISECONDS);

/**
 * @brief Drops the current association so new credentials can be applied.
 *
 * The next connectToWifi() call starts a fresh association attempt.
 */
void forgetWifiAssociation();
