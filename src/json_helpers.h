#pragma once

#include <Arduino.h>

/**
 * @file json_helpers.h
 * @brief Minimal JSON helpers used by the BLE and book-swap protocols.
 */

/**
 * @brief Extracts a top-level string field from a JSON object.
 *
 * The helper intentionally implements only the small subset needed by the
 * device protocols. It handles escaped quotes but does not parse nested
 * objects or non-string values.
 *
 * @param json JSON text to scan.
 * @param key Field name to look up.
 * @return Field value, or an empty string when the field is missing.
 */
String extractJsonStringField(const String &json, const char *key);
