#include "device_api_client.h"

#include <Arduino.h>
#include <WiFi.h>

#include "application_config.h"
#include "device_config.h"
#include "json_helpers.h"
#include "network_endpoints.h"
#include "persistent_https_connection.h"
#include "wifi_service.h"

namespace {

/** @brief JSON text that precedes the base64 image field. */
constexpr const char *IMAGE_BASE64_PREFIX = "{\"imageBytesBase64\":\"";

/** @brief JSON text that follows the base64 image field for page requests. */
constexpr const char *IMAGE_SUFFIX = "\",\"flattened\":false}";

/**
 * @brief Returns the shared device API connection used by the main loop task.
 *
 * @return Persistent connection to the device API host.
 */
PersistentHttpsConnection &deviceApiConnection() {
  static PersistentHttpsConnection connection(READER_API_HOST,
                                              READER_API_PORT);
  return connection;
}

/**
 * @brief Computes the JSON body size for a base64 image request.
 *
 * @param prefix JSON text before the image.
 * @param imageLength Image byte count.
 * @param suffix JSON text after the image.
 * @return Total body size in bytes.
 */
size_t computeBase64BodySize(const String &prefix, size_t imageLength,
                             const String &suffix) {
  const size_t encodedLength = 4 * ((imageLength + 2) / 3);
  return prefix.length() + encodedLength + suffix.length();
}

/**
 * @brief Logs the response body of a failed request.
 *
 * @param response Response returned by the server.
 */
void logErrorResponseBody(const PersistentHttpsConnection::Response &response) {
  if (response.statusCode < 400 || response.body.isEmpty()) {
    return;
  }
  String bodyText = response.body;
  bodyText.replace("\r", " ");
  bodyText.replace("\n", " ");
  Serial.printf("HTTP_ERROR_BODY %.240s\n", bodyText.c_str());
}

}  // namespace

bool prepareDeviceApiConnection() {
  if (!connectToWifi(application_config::WIFI_CONNECT_TIMEOUT_MILLISECONDS)) {
    return false;
  }
  return deviceApiConnection().connectIfNeeded();
}

void closeDeviceApiConnection() { deviceApiConnection().close(); }

bool uploadPageTurningEvent(const uint8_t *jpegData, size_t jpegLength,
                            const String &bookIdentifier) {
  if (bookIdentifier.isEmpty()) {
    Serial.println("HTTP_UPLOAD_SKIPPED reason=no_book_id");
    return false;
  }
  if (jpegData == nullptr || jpegLength == 0) {
    Serial.println("HTTP_UPLOAD_SKIPPED reason=empty_image");
    return false;
  }
  if (!connectToWifi(application_config::WIFI_CONNECT_TIMEOUT_MILLISECONDS)) {
    return false;
  }

  const String prefix(IMAGE_BASE64_PREFIX);
  const String suffix = String("\",\"flattened\":false,\"bookId\":\"") +
                        bookIdentifier + "\"}";
  const size_t bodyBytes =
      computeBase64BodySize(prefix, jpegLength, suffix);
  Serial.printf("HTTP_IMAGE flattened=false bytes=%u\n",
                static_cast<unsigned>(jpegLength));
  Serial.printf("HTTP_UPLOAD_BEGIN jpeg_bytes=%u body_bytes=%u rssi=%d\n",
                static_cast<unsigned>(jpegLength),
                static_cast<unsigned>(bodyBytes), WiFi.RSSI());

  PersistentHttpsConnection::Response response;
  const bool completed = deviceApiConnection().postJsonWithBase64(
      network_endpoints::pageTurningPath(), prefix, jpegData, jpegLength, suffix,
      network_endpoints::authenticationHeaders(), response,
      application_config::PAGE_UPLOAD_RESPONSE_TIMEOUT_MILLISECONDS);
  logErrorResponseBody(response);
  Serial.printf("HTTP_RESULT status=%d bytes=%u\n", response.statusCode,
                static_cast<unsigned>(jpegLength));
  return completed && response.statusCode >= 200 && response.statusCode < 300;
}

bool identifyBookCover(const uint8_t *jpegData, size_t jpegLength,
                       String &bookIdentifier) {
  bookIdentifier = "";
  if (jpegData == nullptr || jpegLength == 0) {
    return false;
  }
  if (!connectToWifi(30000)) {
    return false;
  }
  // The camera path captures the raw upright sensor image; it does not perform
  // geometric cover flattening, so report flattened=false honestly.
  const String prefix(IMAGE_BASE64_PREFIX);
  const String suffix(IMAGE_SUFFIX);

  PersistentHttpsConnection::Response response;
  const bool completed = deviceApiConnection().postJsonWithBase64(
      network_endpoints::bookSwapPath(), prefix, jpegData, jpegLength, suffix,
      network_endpoints::authenticationHeaders(), response,
      application_config::PAGE_UPLOAD_RESPONSE_TIMEOUT_MILLISECONDS);
  if (completed) {
    bookIdentifier = extractJsonStringField(response.body, "bookId");
  }
  Serial.printf("BOOK_SWAP status=%d response_bytes=%u book_id=%s\n",
                response.statusCode,
                static_cast<unsigned>(response.body.length()),
                bookIdentifier.isEmpty() ? "missing" : "received");
  if (response.statusCode != 200) {
    String errorBody = response.body;
    errorBody.replace("\r", " ");
    errorBody.replace("\n", " ");
    Serial.printf("BOOK_SWAP_ERROR %.220s\n", errorBody.c_str());
  }
  return completed && response.statusCode == 200 && !bookIdentifier.isEmpty();
}

bool sendPagePreviewFrame(const uint8_t *jpegData, size_t jpegLength) {
  if (jpegData == nullptr || jpegLength == 0) {
    Serial.println("STREAM_BASE64_ENCODE_FAIL");
    return false;
  }
  if (!connectToWifi(application_config::WIFI_CONNECT_TIMEOUT_MILLISECONDS)) {
    return false;
  }
  const String prefix(IMAGE_BASE64_PREFIX);
  const String suffix(IMAGE_SUFFIX);

  PersistentHttpsConnection::Response response;
  const bool completed = deviceApiConnection().postJsonWithBase64(
      network_endpoints::pagePreviewPath(), prefix, jpegData, jpegLength, suffix,
      network_endpoints::authenticationHeaders(), response,
      application_config::PAGE_PREVIEW_RESPONSE_TIMEOUT_MILLISECONDS);
  Serial.printf("STREAM_RESPONSE status=%d\n", response.statusCode);
  return completed && response.statusCode >= 200 && response.statusCode < 300;
}
