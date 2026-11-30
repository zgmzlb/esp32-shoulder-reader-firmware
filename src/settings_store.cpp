#include "settings_store.h"

#include <Preferences.h>

#include "device_config.h"
#include "device_state.h"

namespace {

/** @brief Preferences namespace shared with earlier firmware versions. */
constexpr const char *PREFERENCES_NAMESPACE = "reader";

/** @brief Key that stores the Wi-Fi network name. */
constexpr const char *NETWORK_NAME_KEY = "ssid";

/** @brief Key that stores the Wi-Fi password. */
constexpr const char *NETWORK_PASSWORD_KEY = "password";

/** @brief Key that stores the current book identifier. */
constexpr const char *BOOK_IDENTIFIER_KEY = "bookId";

Preferences readerPreferences;

/**
 * @brief Opens the preferences namespace for reading or writing.
 *
 * @param readOnly True for a read-only session.
 * @return True when the namespace opened successfully.
 */
bool openPreferences(bool readOnly) {
  return readerPreferences.begin(PREFERENCES_NAMESPACE, readOnly);
}

}  // namespace

bool loadStoredSettings() {
  // Always initialize runtime settings from the firmware defaults first. This
  // keeps a freshly erased NVS usable and allows the board to connect before
  // credentials have been provisioned over BLE.
  DeviceState &state = deviceState();
  state.configuredNetworkName = READER_WIFI_SSID;
  state.configuredNetworkPassword = READER_WIFI_PASSWORD;
  state.currentBookIdentifier = "";

  if (!openPreferences(true)) {
    return false;
  }
  state.configuredNetworkName =
      readerPreferences.getString(NETWORK_NAME_KEY, READER_WIFI_SSID);
  state.configuredNetworkPassword =
      readerPreferences.getString(NETWORK_PASSWORD_KEY, READER_WIFI_PASSWORD);
  state.currentBookIdentifier =
      readerPreferences.getString(BOOK_IDENTIFIER_KEY, "");
  readerPreferences.end();
  return true;
}

bool saveNetworkCredentials(const String &networkName,
                            const String &networkPassword) {
  if (!openPreferences(false)) {
    return false;
  }
  const size_t storedNameLength =
      readerPreferences.putString(NETWORK_NAME_KEY, networkName);
  const size_t storedPasswordLength =
      readerPreferences.putString(NETWORK_PASSWORD_KEY, networkPassword);
  readerPreferences.end();
  if (storedNameLength != networkName.length() ||
      storedPasswordLength != networkPassword.length()) {
    return false;
  }
  DeviceState &state = deviceState();
  state.configuredNetworkName = networkName;
  state.configuredNetworkPassword = networkPassword;
  return true;
}

bool saveBookIdentifier(const String &bookIdentifier) {
  if (!openPreferences(false)) {
    return false;
  }
  const size_t storedLength =
      readerPreferences.putString(BOOK_IDENTIFIER_KEY, bookIdentifier);
  readerPreferences.end();
  if (storedLength != bookIdentifier.length()) {
    return false;
  }
  deviceState().currentBookIdentifier = bookIdentifier;
  return true;
}
