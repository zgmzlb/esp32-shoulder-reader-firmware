#include "persistent_https_connection.h"

#include <stdlib.h>

#include <mbedtls/base64.h>

#include "application_config.h"

namespace {

/** @brief Maximum accepted length of one HTTP header line. */
constexpr int MAXIMUM_HEADER_LINE_BYTES = 512;

/** @brief Maximum number of bytes drained from a chunked body. */
constexpr uint32_t MAXIMUM_CHUNKED_DRAIN_BYTES = 4 * 1024 * 1024;

/** @brief Binary bytes encoded per base64 streaming chunk. */
constexpr size_t BASE64_SOURCE_CHUNK_BYTES = 3 * 256;

/** @brief Encoded bytes produced per base64 streaming chunk. */
constexpr size_t BASE64_OUTPUT_CHUNK_BYTES = 4 * 256;

}  // namespace

PersistentHttpsConnection::PersistentHttpsConnection(const char *hostname,
                                                     uint16_t port)
    : hostname_(hostname), port_(port) {}

PersistentHttpsConnection::~PersistentHttpsConnection() { close(); }

bool PersistentHttpsConnection::post(const String &path, const String &body,
                                     const String &extraHeaders,
                                     Response &response,
                                     uint32_t responseTimeoutMilliseconds) {
  response.statusCode = -1;
  response.body = "";
  if (!connectIfNeeded()) {
    return false;
  }

  const String header =
      buildRequestHeader(path, body.length(), extraHeaders);
  const uint32_t sendDeadlineMilliseconds =
      millis() + application_config::NETWORK_SEND_TIMEOUT_MILLISECONDS;
  if (!sendAll(reinterpret_cast<const uint8_t *>(header.c_str()),
               header.length(), sendDeadlineMilliseconds)) {
    close();
    return false;
  }
  if (!body.isEmpty() &&
      !sendAll(reinterpret_cast<const uint8_t *>(body.c_str()), body.length(),
               sendDeadlineMilliseconds)) {
    close();
    return false;
  }
  return finishRequest(response, responseTimeoutMilliseconds);
}

bool PersistentHttpsConnection::postJsonWithBase64(
    const String &path, const String &jsonPrefix, const uint8_t *binaryData,
    size_t binaryLength, const String &jsonSuffix,
    const String &extraHeaders, Response &response,
    uint32_t responseTimeoutMilliseconds) {
  response.statusCode = -1;
  response.body = "";
  if (!connectIfNeeded()) {
    return false;
  }

  const size_t encodedLength = 4 * ((binaryLength + 2) / 3);
  const size_t contentLength =
      jsonPrefix.length() + encodedLength + jsonSuffix.length();
  const String header = buildRequestHeader(path, contentLength, extraHeaders);
  const uint32_t sendDeadlineMilliseconds =
      millis() + application_config::NETWORK_SEND_TIMEOUT_MILLISECONDS;
  if (!sendAll(reinterpret_cast<const uint8_t *>(header.c_str()),
               header.length(), sendDeadlineMilliseconds) ||
      !sendAll(reinterpret_cast<const uint8_t *>(jsonPrefix.c_str()),
               jsonPrefix.length(), sendDeadlineMilliseconds)) {
    close();
    return false;
  }

  uint8_t encodedChunk[BASE64_OUTPUT_CHUNK_BYTES + 1];
  size_t offset = 0;
  while (offset < binaryLength) {
    const size_t remaining = binaryLength - offset;
    const size_t chunkLength =
        remaining < BASE64_SOURCE_CHUNK_BYTES ? remaining
                                              : BASE64_SOURCE_CHUNK_BYTES;
    size_t written = 0;
    const int resultCode = mbedtls_base64_encode(
        encodedChunk, sizeof(encodedChunk), &written, binaryData + offset,
        chunkLength);
    if (resultCode != 0) {
      close();
      return false;
    }
    if (written > 0 &&
        !sendAll(encodedChunk, written, sendDeadlineMilliseconds)) {
      close();
      return false;
    }
    offset += chunkLength;
  }
  if (!jsonSuffix.isEmpty() &&
      !sendAll(reinterpret_cast<const uint8_t *>(jsonSuffix.c_str()),
               jsonSuffix.length(), sendDeadlineMilliseconds)) {
    close();
    return false;
  }
  return finishRequest(response, responseTimeoutMilliseconds);
}

String PersistentHttpsConnection::buildRequestHeader(
    const String &path, size_t contentLength,
    const String &extraHeaders) const {
  String header;
  header.reserve(256 + extraHeaders.length());
  header += "POST ";
  header += path;
  header += " HTTP/1.1\r\nHost: ";
  header += hostname_;
  header += "\r\nUser-Agent: ";
  header += application_config::READER_USER_AGENT;
  header +=
      "\r\nContent-Type: application/json\r\nConnection: keep-alive\r\n"
      "Content-Length: ";
  header += static_cast<unsigned int>(contentLength);
  header += "\r\n";
  if (!extraHeaders.isEmpty()) {
    header += extraHeaders;
    if (!extraHeaders.endsWith("\r\n")) {
      header += "\r\n";
    }
  }
  header += "\r\n";
  return header;
}

bool PersistentHttpsConnection::finishRequest(
    Response &response, uint32_t responseTimeoutMilliseconds) {
  bool shouldClose = false;
  const uint32_t responseDeadlineMilliseconds =
      millis() + responseTimeoutMilliseconds;
  if (!readResponse(response, shouldClose, responseDeadlineMilliseconds)) {
    close();
    return false;
  }
  if (shouldClose) {
    close();
  }
  return response.statusCode > 0;
}

bool PersistentHttpsConnection::connectIfNeeded() {
  if (client_.connected()) {
    return true;
  }
  close();
  if (!configured_) {
    configured_ = true;
  }
  const int connectResult = client_.connect(
      hostname_.c_str(), port_,
      static_cast<int32_t>(
          application_config::NETWORK_CONNECT_TIMEOUT_MILLISECONDS));
  if (connectResult != 1) {
    close();
    return false;
  }
  // Disable Nagle so small JSON requests are not delayed by ACK coalescing.
  client_.setNoDelay(true);
  return true;
}

void PersistentHttpsConnection::close() { client_.stop(); }

bool PersistentHttpsConnection::isOpen() { return client_.connected() != 0; }

bool PersistentHttpsConnection::sendAll(const uint8_t *data, size_t length,
                                        uint32_t deadlineMilliseconds) {
  size_t offset = 0;
  while (offset < length) {
    const size_t written = client_.write(data + offset, length - offset);
    offset += written;
    if (offset >= length) {
      return true;
    }
    if (written == 0 && !client_.connected()) {
      return false;
    }
    if (static_cast<int32_t>(millis() - deadlineMilliseconds) >= 0) {
      return false;
    }
    delay(1);
  }
  return true;
}

int PersistentHttpsConnection::readByte(uint32_t deadlineMilliseconds) {
  while (client_.available() <= 0) {
    if (!client_.connected()) {
      return -1;
    }
    if (static_cast<int32_t>(millis() - deadlineMilliseconds) >= 0) {
      return -1;
    }
    delay(1);
  }
  return client_.read();
}

bool PersistentHttpsConnection::readLine(String &line,
                                         uint32_t deadlineMilliseconds) {
  line = "";
  while (true) {
    const int value = readByte(deadlineMilliseconds);
    if (value < 0) {
      return false;
    }
    if (value == '\n') {
      if (line.length() > 0 && line[line.length() - 1] == '\r') {
        line.remove(line.length() - 1);
      }
      return true;
    }
    if (line.length() < MAXIMUM_HEADER_LINE_BYTES) {
      line += static_cast<char>(value);
    }
  }
}

bool PersistentHttpsConnection::readResponse(Response &response,
                                             bool &shouldClose,
                                             uint32_t deadlineMilliseconds) {
  shouldClose = false;
  for (;;) {
    String statusLine;
    if (!readLine(statusLine, deadlineMilliseconds)) {
      return false;
    }
    const int firstSpace = statusLine.indexOf(' ');
    if (!statusLine.startsWith("HTTP/1.") || firstSpace < 0) {
      return false;
    }
    response.statusCode =
        statusLine.substring(firstSpace + 1, firstSpace + 4).toInt();
    if (statusLine.startsWith("HTTP/1.0")) {
      shouldClose = true;
    }

    int contentLength = -1;
    bool chunked = false;
    for (;;) {
      String headerLine;
      if (!readLine(headerLine, deadlineMilliseconds)) {
        return false;
      }
      if (headerLine.isEmpty()) {
        break;
      }
      String lowerCaseLine = headerLine;
      lowerCaseLine.toLowerCase();
      if (lowerCaseLine.startsWith("content-length:")) {
        contentLength = lowerCaseLine.substring(15).toInt();
      } else if (lowerCaseLine.startsWith("transfer-encoding:") &&
                 lowerCaseLine.indexOf("chunked") >= 0) {
        chunked = true;
      } else if (lowerCaseLine.startsWith("connection:") &&
                 lowerCaseLine.indexOf("close") >= 0) {
        shouldClose = true;
      }
    }

    if (response.statusCode >= 100 && response.statusCode < 200) {
      // Interim response such as 100 Continue; read the real response next.
      continue;
    }
    if (chunked) {
      return readChunkedBody(response.body, deadlineMilliseconds);
    }
    if (contentLength > 0) {
      return readFixedBody(contentLength, response.body,
                           deadlineMilliseconds);
    }
    return true;
  }
}

bool PersistentHttpsConnection::readFixedBody(int contentLength, String &body,
                                              uint32_t deadlineMilliseconds) {
  body = "";
  const uint32_t reserveBytes =
      static_cast<uint32_t>(contentLength) <
              application_config::MAXIMUM_RESPONSE_BODY_BYTES
          ? static_cast<uint32_t>(contentLength)
          : application_config::MAXIMUM_RESPONSE_BODY_BYTES;
  body.reserve(reserveBytes);
  for (int index = 0; index < contentLength; ++index) {
    const int value = readByte(deadlineMilliseconds);
    if (value < 0) {
      return false;
    }
    appendBodyByte(body, value);
  }
  return true;
}

bool PersistentHttpsConnection::readChunkedBody(
    String &body, uint32_t deadlineMilliseconds) {
  body = "";
  uint32_t drainedBytes = 0;
  for (;;) {
    String sizeLine;
    if (!readLine(sizeLine, deadlineMilliseconds)) {
      return false;
    }
    const int extensionPosition = sizeLine.indexOf(';');
    if (extensionPosition >= 0) {
      sizeLine.remove(extensionPosition);
    }
    sizeLine.trim();
    if (sizeLine.isEmpty()) {
      continue;
    }
    char *parseEnd = nullptr;
    const unsigned long chunkSize =
        strtoul(sizeLine.c_str(), &parseEnd, 16);
    if (parseEnd == sizeLine.c_str()) {
      return false;
    }
    if (chunkSize == 0) {
      for (;;) {
        String trailerLine;
        if (!readLine(trailerLine, deadlineMilliseconds)) {
          return false;
        }
        if (trailerLine.isEmpty()) {
          return true;
        }
      }
    }
    for (unsigned long index = 0; index < chunkSize; ++index) {
      const int value = readByte(deadlineMilliseconds);
      if (value < 0) {
        return false;
      }
      appendBodyByte(body, value);
      ++drainedBytes;
      if (drainedBytes > MAXIMUM_CHUNKED_DRAIN_BYTES) {
        return false;
      }
    }
    String terminatorLine;
    if (!readLine(terminatorLine, deadlineMilliseconds) ||
        !terminatorLine.isEmpty()) {
      return false;
    }
  }
}

void PersistentHttpsConnection::appendBodyByte(String &body, int value) {
  if (body.length() < application_config::MAXIMUM_RESPONSE_BODY_BYTES) {
    body += static_cast<char>(value);
  }
}
