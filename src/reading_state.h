#pragma once

#include <stdint.h>

#include "application_config.h"
#include "page_confirmation.h"
#include "reader_types.h"

/**
 * @file reading_state.h
 * @brief Detection baseline and reference signatures for the current page.
 *
 * Two references are kept. The accepted reference follows slow content changes
 * such as lighting, while the anchor reference stays at the page that was
 * accepted first. Comparing against both prevents a gradual change from
 * drifting all the way into a different page without a page-turn event.
 */
struct ReadingState {
  /** Current detector state. */
  ReaderState readerState = ReaderState::Searching;
  /** Signatures extracted from the previous monitor frame. */
  MonitorFeatures previousFeatures;
  /** Whether previousFeatures contains a usable frame. */
  bool hasPreviousFeatures = false;
  /** Whether an accepted baseline page exists. */
  bool hasAcceptedPage = false;
  /** Adaptive page signature of the accepted page. */
  int8_t acceptedPageSignature[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Adaptive whole-scene signature of the accepted page. */
  int8_t acceptedSceneSignature[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Anchored page signature that is never refreshed by similar frames. */
  int8_t anchorPageSignature[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Anchored whole-scene signature that is never refreshed. */
  int8_t anchorSceneSignature[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Whether the monitor baseline must be relearned after a capture. */
  bool rebaseAfterCapture = false;
  /** Uptime in milliseconds when the post-capture rebase started. */
  uint32_t rebaseStartedAtMilliseconds = 0;
  /** Candidate page signature waiting for confirmation. */
  int8_t candidatePageSignature[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Whether a candidate page signature is stored. */
  bool hasCandidatePage = false;
  /** Multi-frame confirmation window. */
  PageConfirmation pageConfirmation;
  /** Whether motion has been observed since the last confirmed page. */
  bool motionSeen = false;
  /** Number of consecutive frames without significant motion. */
  uint8_t stableFrameCount = 0;
  /** Uptime in milliseconds of the last page event upload attempt. */
  uint32_t lastEventAtMilliseconds = 0;
};

/**
 * @brief Returns the process-wide reading state.
 *
 * @return Reference to the shared reading state.
 */
ReadingState &readingState();

/**
 * @brief Clears the detector state and forgets the accepted page.
 *
 * The next valid frame becomes a new baseline and is uploaded as the first
 * page of the current book.
 */
void resetReadingBaseline();

/**
 * @brief Updates the detector state after a capture changed the resolution.
 *
 * @param resolutionRestored Whether the monitor resolution was restored.
 */
void markCaptureCompleted(bool resolutionRestored);
