#pragma once

/** @file secure_http_client.h @brief Transport selected for the API server. */
#include <WiFi.h>

// The current deployment is plain HTTP on port 7860. Keep the alias so the
// connection implementation remains independent of the transport type.
using SecureHttpClient = WiFiClient;
