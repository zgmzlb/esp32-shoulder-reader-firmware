#pragma once

/**
 * @file book_switch_service.h
 * @brief Captures a book cover, identifies it and resets the reading baseline.
 */

/**
 * @brief Captures the current cover and switches to the identified book.
 *
 * On success the new book identifier is persisted and the page detection
 * baseline is reset. On failure the previous book is restored and reading stays
 * paused until the client retries.
 */
void handleBookSwitch();
