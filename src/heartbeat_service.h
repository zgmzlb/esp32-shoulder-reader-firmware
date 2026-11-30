#pragma once

/**
 * @file heartbeat_service.h
 * @brief Periodic device status reporting running on its own FreeRTOS task.
 */

/**
 * @brief Starts the heartbeat task.
 *
 * The task owns its own persistent HTTPS connection, so a slow page upload can
 * never block or delay a heartbeat.
 */
void startHeartbeatTask();
