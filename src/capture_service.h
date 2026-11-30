#pragma once

#include "reader_types.h"

/**
 * @file capture_service.h
 * @brief Captures, optionally flattens, uploads and logs one page event.
 */

/**
 * @brief Captures one page image and uploads it as a page-turn event.
 *
 * The function temporarily switches the sensor to the capture resolution,
 * uploads the JPEG, restores the monitor resolution and then updates the
 * detection baseline.
 *
 * @param pageDistance Signature distance that triggered the event.
 * @param monitorPageBox Page box from the monitor frame.
 * @param manual Whether the capture was requested over the serial console.
 * @param initial Whether this is the first page of the current book.
 * @return True when the monitor resolution was restored successfully.
 */
bool capturePageEvent(float pageDistance, const PageBox &monitorPageBox,
                      bool manual = false, bool initial = false);
