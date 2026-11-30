#include "psram_memory.h"

#include <esp_heap_caps.h>

void *allocatePsram(size_t byteCount) {
  return heap_caps_malloc(byteCount, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
