#include "network_endpoints.h"

#include <string.h>

#include "device_config.h"

namespace network_endpoints {

namespace {

/** @brief Common prefix shared by every device API path. */
constexpr const char *DEVICE_API_PREFIX = "/api/v1/devices/" READER_DEVICE_ID;

}  // namespace

String deviceStatusPath() {
  return String(DEVICE_API_PREFIX) + "/statuses";
}

String pageTurningPath() {
  return String(DEVICE_API_PREFIX) + "/page-turning";
}

String pagePreviewPath() {
  return String(DEVICE_API_PREFIX) + "/page";
}

String bookSwapPath() {
  return String(DEVICE_API_PREFIX) + "/book-swap";
}

String authenticationHeaders() {
#ifdef READER_DEVICE_TOKEN
  const char *token = READER_DEVICE_TOKEN;
  if (strlen(token) > 0) {
    return String("X-Device-Token: ") + token + "\r\n";
  }
#endif
  return String();
}

}  // namespace network_endpoints
