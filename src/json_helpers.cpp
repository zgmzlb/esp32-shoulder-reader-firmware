#include "json_helpers.h"

#include <ctype.h>

String extractJsonStringField(const String &json, const char *key) {
  const String marker = String("\"") + key + "\"";
  int position = json.indexOf(marker);
  if (position < 0) {
    return String();
  }
  position = json.indexOf(':', position + marker.length());
  if (position < 0) {
    return String();
  }
  ++position;
  while (position < static_cast<int>(json.length()) && isspace(json[position])) {
    ++position;
  }
  if (position >= static_cast<int>(json.length()) || json[position] != '"') {
    return String();
  }
  ++position;
  String result;
  bool escaped = false;
  for (; position < static_cast<int>(json.length()); ++position) {
    const char character = json[position];
    if (escaped) {
      result += character;
      escaped = false;
      continue;
    }
    if (character == '\\') {
      escaped = true;
      continue;
    }
    if (character == '"') {
      break;
    }
    result += character;
  }
  return result;
}
