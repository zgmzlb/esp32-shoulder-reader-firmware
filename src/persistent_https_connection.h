#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>

#include "secure_http_client.h"

/**
 * @file persistent_https_connection.h
 * @brief Small keep-alive HTTPS client used by all device API requests.
 *
 * Creating a TLS connection costs roughly one second on this class of device.
 * This client keeps the TLS socket open between requests and frames the HTTP
 * responses explicitly so the socket can be safely reused. A framing error
 * always closes the socket, which prevents one request from reading a stale
 * response that belongs to the previous request.
 */
class PersistentHttpsConnection {
 public:
  /**
   * @brief Parsed HTTP response.
   */
  struct Response {
    /** HTTP status code, or -1 when no response could be parsed. */
    int statusCode = -1;
    /** Response body, truncated to the configured safety limit. */
    String body;
  };

  /**
   * @brief Creates a client for one host and port.
   *
   * @param hostname Server hostname used for DNS, TLS SNI and the Host header.
   * @param port Server port.
   */
  explicit PersistentHttpsConnection(const char *hostname,
                                     uint16_t port = 443);

  /** @brief Closes the socket when the client is destroyed. */
  ~PersistentHttpsConnection();

  /**
   * @brief Sends one POST request and reads the complete response.
   *
   * The response body is always drained, including when it exceeds the
   * in-memory limit, so a successful call leaves the keep-alive connection in a
   * clean state for the next request.
   *
   * @param path Request path, including the leading slash.
   * @param body Request body, sent as application/json.
   * @param extraHeaders Additional header lines, or an empty string.
   * @param response Output response.
   * @param responseTimeoutMilliseconds Maximum time to wait for the response.
   * @return True when a complete response was parsed.
   */
  bool post(const String &path, const String &body,
            const String &extraHeaders, Response &response,
            uint32_t responseTimeoutMilliseconds);

  /**
   * @brief Sends a JSON body whose middle field is streamed as base64.
   *
   * The final body is jsonPrefix + base64(binaryData) + jsonSuffix. The base64
   * text is encoded and written in small chunks so a large image never needs a
   * second full-size copy on the heap.
   *
   * @param path Request path, including the leading slash.
   * @param jsonPrefix JSON text before the base64 value.
   * @param binaryData Binary data to encode.
   * @param binaryLength Number of binary bytes.
   * @param jsonSuffix JSON text after the base64 value.
   * @param extraHeaders Additional header lines, or an empty string.
   * @param response Output response.
   * @param responseTimeoutMilliseconds Maximum time to wait for the response.
   * @return True when a complete response was parsed.
   */
  bool postJsonWithBase64(const String &path, const String &jsonPrefix,
                          const uint8_t *binaryData, size_t binaryLength,
                          const String &jsonSuffix,
                          const String &extraHeaders, Response &response,
                          uint32_t responseTimeoutMilliseconds);

  /**
   * @brief Opens the TCP and TLS connection when it is not already open.
   *
   * @return True when the connection is ready for a request.
   */
  bool connectIfNeeded();

  /** @brief Closes the TCP and TLS connection. */
  void close();

  /** @return True when the socket currently reports an open connection. */
  bool isOpen();

 private:
  /**
   * @brief Builds the HTTP/1.1 request header for a POST request.
   *
   * @param path Request path, including the leading slash.
   * @param contentLength Request body length in bytes.
   * @param extraHeaders Additional header lines, or an empty string.
   * @return Complete header text ending with a blank line.
   */
  String buildRequestHeader(const String &path, size_t contentLength,
                            const String &extraHeaders) const;

  /**
   * @brief Reads the response and closes the socket when required.
   *
   * @param response Output response.
   * @param responseTimeoutMilliseconds Maximum time to wait for the response.
   * @return True when a complete response was parsed.
   */
  bool finishRequest(Response &response,
                     uint32_t responseTimeoutMilliseconds);

  /**
   * @brief Writes a complete buffer before the deadline.
   *
   * @param data Bytes to write.
   * @param length Number of bytes to write.
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return True when every byte was written.
   */
  bool sendAll(const uint8_t *data, size_t length,
               uint32_t deadlineMilliseconds);

  /**
   * @brief Reads one byte, waiting until the deadline for it to arrive.
   *
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return Byte value, or -1 on timeout or disconnect.
   */
  int readByte(uint32_t deadlineMilliseconds);

  /**
   * @brief Reads one LF-terminated line and strips a trailing CR.
   *
   * @param line Output line without the terminator.
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return True when a complete line was read.
   */
  bool readLine(String &line, uint32_t deadlineMilliseconds);

  /**
   * @brief Reads and parses one complete HTTP response.
   *
   * @param response Output response.
   * @param shouldClose Output flag set when the peer requested a close.
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return True when the response framing was valid.
   */
  bool readResponse(Response &response, bool &shouldClose,
                    uint32_t deadlineMilliseconds);

  /**
   * @brief Reads a response body with a known content length.
   *
   * @param contentLength Body length in bytes.
   * @param body Output body.
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return True when the complete body was read.
   */
  bool readFixedBody(int contentLength, String &body,
                     uint32_t deadlineMilliseconds);

  /**
   * @brief Reads a chunked response body.
   *
   * @param body Output body.
   * @param deadlineMilliseconds Absolute uptime deadline.
   * @return True when the complete body was read.
   */
  bool readChunkedBody(String &body, uint32_t deadlineMilliseconds);

  /**
   * @brief Appends a body byte while enforcing the in-memory limit.
   *
   * @param body Output body.
   * @param value Byte value to append.
   */
  void appendBodyByte(String &body, int value);

  /** @brief Server hostname used for DNS, TLS SNI and the Host header. */
  String hostname_;
  /** @brief Server port. */
  uint16_t port_;
  /** @brief Underlying TLS socket. */
  SecureHttpClient client_;
  /** @brief Whether the one-time TLS configuration has been applied. */
  bool configured_ = false;
};
