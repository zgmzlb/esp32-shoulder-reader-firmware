#pragma once

#include <Arduino.h>

/**
 * @file device_state.h
 * @brief Mutable runtime state shared between the firmware services.
 *
 * The state is intentionally small and plain. Camera frames, network sockets
 * and detection signatures keep their own module-local storage instead of
 * being copied here.
 */
struct DeviceState {
  /** Whether the camera initialized successfully. */
  bool cameraReady = false;
  /** Whether the diagnostic preview stream is running. */
  bool streamMode = false;
  /** Whether page-turn detection and uploads are paused. */
  bool readingPaused = false;
  /** Monotonic counter used to build unique page event identifiers. */
  uint32_t eventCounter = 0;
  /** Book identifier returned by the book-swap endpoint. */
  String currentBookIdentifier;
  /** Wi-Fi network name loaded from preferences or BLE configuration. */
  String configuredNetworkName;
  /** Wi-Fi password loaded from preferences or BLE configuration. */
  String configuredNetworkPassword;
  /** Wi-Fi network name received through BLE, waiting to be applied. */
  String pendingNetworkName;
  /** Wi-Fi password received through BLE, waiting to be applied. */
  String pendingNetworkPassword;
  /** Request identifier for the pending Wi-Fi configuration. */
  String pendingNetworkRequestIdentifier;
  /** Request identifier for the pending book change. */
  String pendingBookRequestIdentifier;
  /** Request identifier of the BLE command currently being executed. */
  String activeBleRequestIdentifier;
  /** Set by the BLE task when a Wi-Fi configuration is ready to be applied. */
  volatile bool networkConfigurationPending = false;
  /** Set by the BLE task when a book change is ready to be executed. */
  volatile bool bookChangePending = false;
};

/**
 * @brief Returns the process-wide device state.
 *
 * The instance is created on first use, which happens after the Arduino
 * runtime has started.
 *
 * @return Reference to the shared device state.
 */
DeviceState &deviceState();
