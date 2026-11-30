#include "heartbeat_service.h"

#include <time.h>

#include <Arduino.h>
#include <WiFi.h>

#include "application_config.h"
#include "device_config.h"
#include "network_endpoints.h"
#include "persistent_https_connection.h"
#include "wifi_service.h"

namespace {

/** @brief Uptime values below this point are treated as unsynchronized. */
constexpr time_t MINIMUM_SYNCHRONIZED_TIME = 1700000000;

/**
 * @brief Returns the heartbeat-only connection owned by the heartbeat task.
 *
 * Keeping this connection separate from the device API connection means a long
 * page upload can never delay a heartbeat.
 *
 * @return Persistent connection to the device API host.
 */
PersistentHttpsConnection &heartbeatConnection() {
  static PersistentHttpsConnection connection(READER_API_HOST,
                                              READER_API_PORT);
  return connection;
}

/**
 * @brief Sends one heartbeat request using the dedicated connection.
 */
void sendHeartbeat() {
  if (!connectToWifi(1000)) {
    return;
  }
  const time_t currentTime = time(nullptr);
  if (currentTime < MINIMUM_SYNCHRONIZED_TIME) {
    Serial.println("HEARTBEAT_TIME_UNSYNCED");
    return;
  }

  String body;
  body.reserve(64);
  body = "{\"alive\":true,\"timestamp\":";
  body += static_cast<unsigned long>(currentTime);
  body += "}";

  PersistentHttpsConnection::Response response;
  const uint32_t startedAtMilliseconds = millis();
  heartbeatConnection().post(
      network_endpoints::deviceStatusPath(), body,
      network_endpoints::authenticationHeaders(), response,
      application_config::NETWORK_RESPONSE_TIMEOUT_MILLISECONDS);
  Serial.printf("HEARTBEAT status=%d elapsed_ms=%u\n", response.statusCode,
                static_cast<unsigned>(millis() - startedAtMilliseconds));
}

/**
 * @brief FreeRTOS entry point of the heartbeat task.
 *
 * @param context Unused task context.
 */
void heartbeatTask(void *context) {
  (void)context;
  TickType_t lastWakeTime = xTaskGetTickCount();
  for (;;) {
    sendHeartbeat();
    vTaskDelayUntil(&lastWakeTime,
                    pdMS_TO_TICKS(
                        application_config::HEARTBEAT_INTERVAL_MILLISECONDS));
  }
}

}  // namespace

void startHeartbeatTask() {
  xTaskCreatePinnedToCore(
      heartbeatTask, "device-heartbeat",
      application_config::HEARTBEAT_TASK_STACK_SIZE, nullptr,
      application_config::HEARTBEAT_TASK_PRIORITY, nullptr,
      application_config::HEARTBEAT_TASK_CORE);
}
