#include "device_state.h"

DeviceState &deviceState() {
  static DeviceState state;
  return state;
}
