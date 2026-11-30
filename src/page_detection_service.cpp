#include "page_detection_service.h"

#include <string.h>

#include <Arduino.h>

#include "application_config.h"
#include "camera_service.h"
#include "capture_service.h"
#include "gray_image.h"
#include "reading_state.h"

namespace {

/** @brief Uptime in milliseconds of the previous detection diagnostic line. */
uint32_t lastDetectionLogMilliseconds = 0;

/**
 * @brief Clears every pending detection window after a failed frame.
 *
 * @param state Shared reading state to reset.
 */
void abandonCurrentFrame(ReadingState &state) {
  state.readerState = ReaderState::Searching;
  state.hasPreviousFeatures = false;
  state.stableFrameCount = 0;
  state.hasCandidatePage = false;
  state.pageConfirmation.reset();
}

}  // namespace

void processMonitorFrame() {
  const uint32_t frameStartedMilliseconds = millis();
  MonitorFeatures current;
  if (!captureMonitorFeatures(current)) {
    abandonCurrentFrame(readingState());
    return;
  }

  ReadingState &state = readingState();
  if (!state.hasPreviousFeatures) {
    state.previousFeatures = current;
    state.hasPreviousFeatures = true;
    state.stableFrameCount = 1;
    state.readerState = ReaderState::Settling;
    return;
  }

  const float motion = computeShiftedDistance(
      state.previousFeatures.motion, current.motion,
      application_config::MOTION_GRID_WIDTH,
      application_config::MOTION_GRID_HEIGHT,
      application_config::MOTION_SIGNATURE_MAXIMUM_SHIFT);
  if (millis() - lastDetectionLogMilliseconds >=
      application_config::DETECTION_LOG_INTERVAL_MILLISECONDS) {
    lastDetectionLogMilliseconds = millis();
    Serial.printf("DETECT_SAMPLE frame_ms=%u motion=%.3f stable=%u baseline=%s\n",
                  static_cast<unsigned>(millis() - frameStartedMilliseconds),
                  motion, static_cast<unsigned>(state.stableFrameCount),
                  state.hasAcceptedPage ? "yes" : "no");
  }
  state.previousFeatures = current;

  if (motion >= application_config::MOTION_THRESHOLD) {
    state.readerState = ReaderState::Moving;
    state.motionSeen = true;
    state.stableFrameCount = 0;
    state.hasCandidatePage = false;
    state.pageConfirmation.reset();
    return;
  }
  if (motion > application_config::STABLE_THRESHOLD) {
    state.readerState = ReaderState::Settling;
    state.stableFrameCount = 0;
    state.hasCandidatePage = false;
    state.pageConfirmation.reset();
    return;
  }

  state.readerState = ReaderState::Settling;
  if (state.stableFrameCount < UINT8_MAX) {
    ++state.stableFrameCount;
  }
  if (state.stableFrameCount < application_config::STABLE_FRAMES_REQUIRED) {
    return;
  }

  state.readerState = ReaderState::Stable;
  // Resolution changes alter automatic exposure. Learn the monitor baseline
  // after returning to QVGA instead of interpreting that change as a turn.
  if (state.rebaseAfterCapture) {
    if (millis() - state.rebaseStartedAtMilliseconds <
        application_config::REBASE_SETTLE_MILLISECONDS) {
      return;
    }
    memcpy(state.acceptedPageSignature, current.page,
           sizeof(state.acceptedPageSignature));
    memcpy(state.acceptedSceneSignature, current.scene,
           sizeof(state.acceptedSceneSignature));
    memcpy(state.anchorPageSignature, current.page,
           sizeof(state.anchorPageSignature));
    memcpy(state.anchorSceneSignature, current.scene,
           sizeof(state.anchorSceneSignature));
    state.rebaseAfterCapture = false;
    state.motionSeen = false;
    Serial.println("MONITOR_BASELINE_RESTORED");
    return;
  }

  const bool initial = !state.hasAcceptedPage;
  // Compare page content with translation tolerance, not just motion.
  const float pageDistance =
      initial ? 0.0f
              : computeShiftedDistance(
                    state.acceptedPageSignature, current.page,
                    application_config::PAGE_GRID_WIDTH,
                    application_config::PAGE_GRID_HEIGHT,
                    application_config::PAGE_SIGNATURE_MAXIMUM_SHIFT);
  const float sceneDistance =
      initial ? 0.0f
              : computeShiftedDistance(
                    state.acceptedSceneSignature, current.scene,
                    application_config::PAGE_GRID_WIDTH,
                    application_config::PAGE_GRID_HEIGHT,
                    application_config::PAGE_SIGNATURE_MAXIMUM_SHIFT);
  const float anchorDistance =
      initial ? 0.0f
              : computeShiftedDistance(
                    state.anchorPageSignature, current.page,
                    application_config::PAGE_GRID_WIDTH,
                    application_config::PAGE_GRID_HEIGHT,
                    application_config::PAGE_SIGNATURE_MAXIMUM_SHIFT);
  const float anchorSceneDistance =
      initial ? 0.0f
              : computeShiftedDistance(
                    state.anchorSceneSignature, current.scene,
                    application_config::PAGE_GRID_WIDTH,
                    application_config::PAGE_GRID_HEIGHT,
                    application_config::PAGE_SIGNATURE_MAXIMUM_SHIFT);
  // Refresh similar accepted content, otherwise require consecutive similar
  // changed frames. No prerequisite motion spike is needed.
  if (!initial &&
      pageDistance < application_config::REFRESH_PAGE_DISTANCE &&
      sceneDistance < application_config::REFRESH_SCENE_DISTANCE &&
      anchorDistance < application_config::PAGE_CHANGE_THRESHOLD &&
      anchorSceneDistance < application_config::ANCHOR_SCENE_DISTANCE) {
    memcpy(state.acceptedPageSignature, current.page,
           sizeof(state.acceptedPageSignature));
    memcpy(state.acceptedSceneSignature, current.scene,
           sizeof(state.acceptedSceneSignature));
  }
  const bool isEligible =
      initial ||
      ((pageDistance >= application_config::PAGE_CHANGE_THRESHOLD ||
        anchorDistance >= application_config::PAGE_CHANGE_THRESHOLD) &&
       (sceneDistance >= application_config::SCENE_CHANGE_THRESHOLD ||
        anchorSceneDistance >= application_config::SCENE_CHANGE_THRESHOLD) &&
       millis() - state.lastEventAtMilliseconds >=
           application_config::EVENT_COOLDOWN_MILLISECONDS);
  const bool matchesCandidate =
      state.hasCandidatePage &&
      computeShiftedDistance(
          state.candidatePageSignature, current.page,
          application_config::PAGE_GRID_WIDTH,
          application_config::PAGE_GRID_HEIGHT,
          application_config::CANDIDATE_SIGNATURE_MAXIMUM_SHIFT) <
          application_config::CANDIDATE_MATCH_DISTANCE;
  const bool isConfirmed =
      state.pageConfirmation.update(millis(), isEligible, matchesCandidate,
                                    initial);
  if (!isEligible) {
    state.hasCandidatePage = false;
    if (pageDistance < application_config::IDLE_PAGE_DISTANCE &&
        sceneDistance < application_config::IDLE_SCENE_DISTANCE) {
      state.motionSeen = false;
    }
    return;
  }
  if (!matchesCandidate) {
    memcpy(state.candidatePageSignature, current.page,
           sizeof(state.candidatePageSignature));
    state.hasCandidatePage = true;
  }
  if (!isConfirmed) {
    return;
  }

  Serial.printf("PAGE_CONFIRMED reason=%s at_ms=%u distance=%.3f scene=%.3f "
                "motion=%.3f\n",
                initial ? "initial" : "turn",
                static_cast<unsigned>(millis()), pageDistance, sceneDistance,
                motion);
  memcpy(state.acceptedPageSignature, current.page,
         sizeof(state.acceptedPageSignature));
  memcpy(state.acceptedSceneSignature, current.scene,
         sizeof(state.acceptedSceneSignature));
  memcpy(state.anchorPageSignature, current.page,
         sizeof(state.anchorPageSignature));
  memcpy(state.anchorSceneSignature, current.scene,
         sizeof(state.anchorSceneSignature));
  state.hasAcceptedPage = true;
  state.hasCandidatePage = false;
  state.pageConfirmation.reset();
  state.motionSeen = false;
  if (initial) {
    Serial.println("BASELINE_ACCEPTED FIRST_PAGE_UPLOAD");
  }
  capturePageEvent(pageDistance, current.pageBox, false, initial);
}
