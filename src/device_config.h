#pragma once

// Board-specific credentials are loaded first from the ignored local file.
#if __has_include("device_config.local.h")
#include "device_config.local.h"
#endif

// Public fallback configuration. Put board-specific credentials in
// device_config.local.h; that file is ignored by Git.
#ifndef READER_WIFI_SSID
#define READER_WIFI_SSID "your-hotspot-name"
#endif
#ifndef READER_WIFI_PASSWORD
#define READER_WIFI_PASSWORD "your-hotspot-password"
#endif
#ifndef READER_DEVICE_ID
#define READER_DEVICE_ID "your-device-id"
#endif
#ifndef READER_API_HOST
#define READER_API_HOST "47.102.199.230"
#endif
#ifndef READER_API_PORT
#define READER_API_PORT 7860
#endif
#ifndef READER_CLIENT_ENDPOINT
#define READER_CLIENT_ENDPOINT "http://" READER_API_HOST ":7860/api/v1/devices/" READER_DEVICE_ID "/page-turning"
#endif
#ifndef READER_SERIAL_FALLBACK
#define READER_SERIAL_FALLBACK 0
#endif

