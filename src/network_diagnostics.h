#pragma once

/**
 * @file network_diagnostics.h
 * @brief Serial-triggered network connectivity test.
 */

/**
 * @brief Requests the configured API server and prints timing and status details.
 *
 * This command is diagnostic only and does not touch the device API client.
 */
void runHttpTest();
