#include "network_diagnostics.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "secure_http_client.h"
#include "wifi_service.h"

void runHttpTest() {
  const uint32_t startedAtMilliseconds = millis();
  if (!connectToWifi(15000)) {
    Serial.println("HTTP_TEST WIFI_FAIL");
    return;
  }
  const uint32_t wifiReadyAtMilliseconds = millis();
  SecureHttpClient client;
  HTTPClient http;
  http.setTimeout(20000);
  const uint32_t beginStartedAtMilliseconds = millis();
  if (!http.begin(client, "http://47.102.199.230:7860/")) {
    Serial.printf("HTTP_TEST BEGIN_FAIL wifi_ms=%u total_ms=%u\n",
                  static_cast<unsigned>(wifiReadyAtMilliseconds -
                                        startedAtMilliseconds),
                  static_cast<unsigned>(millis() - startedAtMilliseconds));
    return;
  }
  const uint32_t beginCompletedAtMilliseconds = millis();
  const int status = http.GET();
  const uint32_t requestCompletedAtMilliseconds = millis();
  const int contentLength = http.getSize();
  http.end();
  Serial.printf(
      "HTTP_TEST status=%d content_length=%d wifi_ms=%u begin_ms=%u "
      "request_ms=%u total_ms=%u rssi=%d ip=%s\n",
      status, contentLength,
      static_cast<unsigned>(wifiReadyAtMilliseconds -
                            startedAtMilliseconds),
      static_cast<unsigned>(beginCompletedAtMilliseconds -
                            beginStartedAtMilliseconds),
      static_cast<unsigned>(requestCompletedAtMilliseconds -
                            beginCompletedAtMilliseconds),
      static_cast<unsigned>(requestCompletedAtMilliseconds -
                            startedAtMilliseconds),
      WiFi.RSSI(), WiFi.localIP().toString().c_str());
}
