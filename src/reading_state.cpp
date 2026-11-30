#include "reading_state.h"

#include <Arduino.h>

ReadingState &readingState() {
  static ReadingState state;
  return state;
}

void resetReadingBaseline() {
  ReadingState &state = readingState();
  state.readerState = ReaderState::Searching;
  state.hasPreviousFeatures = false;
  state.hasAcceptedPage = false;
  state.rebaseAfterCapture = false;
  state.hasCandidatePage = false;
  state.pageConfirmation.reset();
  state.motionSeen = false;
  state.stableFrameCount = 0;
  Serial.println("BASELINE_RESET");
}

void markCaptureCompleted(bool resolutionRestored) {
  ReadingState &state = readingState();
  state.lastEventAtMilliseconds = millis();
  state.hasPreviousFeatures = false;
  state.stableFrameCount = 0;
  state.rebaseAfterCapture = resolutionRestored && state.hasAcceptedPage;
  state.rebaseStartedAtMilliseconds = millis();
}
