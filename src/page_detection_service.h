#pragma once

/**
 * @file page_detection_service.h
 * @brief Motion and content based page-turn detection.
 */

/**
 * @brief Processes one monitor frame through the page-turn state machine.
 *
 * The function captures a frame, compares it with the previous frame, waits for
 * motion to settle and then compares page and scene signatures against the
 * accepted and anchored references. A confirmed change triggers a page upload.
 */
void processMonitorFrame();
