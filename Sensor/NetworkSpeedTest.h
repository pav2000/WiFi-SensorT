#pragma once

#include <Arduino.h>
#include <NetworkClient.h>
#include <errno.h>
#include <esp_random.h>
#include <lwip/sockets.h>

class NetworkSpeedTest {
public:
  bool start(const NetworkClient& client, uint32_t now) {
    if (client_.fd() >= 0) return false;
    esp_fill_random(buffer_, sizeof(buffer_));
    client_ = client; // Keep the socket alive after WebServer releases its reference.
    startedAt_ = now;
    lastProgressAt_ = now;
    headerSent_ = 0;
    remaining_ = contentLength_;
    ticks_ = 0;
    blockedTicks_ = 0;
    return true;
  }

  void tick(uint32_t now) {
    const int socket = client_.fd();
    if (socket < 0) return;
    if (now - startedAt_ >= 60000 || now - lastProgressAt_ >= 8000) {
      finish(now);
      return;
    }
    ++ticks_;

    // Bound the work on each loop and leave TCP backpressure to the next tick.
    for (unsigned attempt = 0; attempt < 4; ++attempt) {
      const size_t headerLeft = sizeof(header_) - 1 - headerSent_;
      const void* data = headerLeft ? static_cast<const void*>(header_ + headerSent_) : buffer_;
      const size_t length = headerLeft ? headerLeft : min(remaining_, sizeof(buffer_));
      const int sent = ::send(socket, data, length, MSG_DONTWAIT);
      if (sent <= 0) {
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS)) {
          if (attempt == 0) ++blockedTicks_;
        } else if (sent == 0 || errno != EINTR) {
          finish(now);
        }
        return;
      }
      lastProgressAt_ = now;
      if (headerLeft) {
        headerSent_ += sent;
      } else {
        remaining_ -= sent;
        if (remaining_ == 0) {
          finish(now);
          return;
        }
      }
      if (static_cast<size_t>(sent) < length) return;
    }
  }

private:
  void finish(uint32_t now) {
    client_.stop();
    Serial.printf("SPEEDTEST: queued=%lu bytes elapsed=%lu ms TCP blocked=%lu/%lu ticks\n",
                  static_cast<unsigned long>(contentLength_ - remaining_),
                  static_cast<unsigned long>(now - startedAt_),
                  static_cast<unsigned long>(blockedTicks_), static_cast<unsigned long>(ticks_));
  }

  static constexpr size_t contentLength_ = 1024 * 1024;
  static constexpr char header_[] =
      "HTTP/1.1 200 OK\r\n"
      "Content-Type: application/octet-stream\r\n"
      "Content-Length: 1048576\r\n"
      "Cache-Control: no-store\r\n"
      "Connection: close\r\n\r\n";

  NetworkClient client_;
  uint8_t buffer_[8192];
  uint32_t startedAt_ = 0;
  uint32_t lastProgressAt_ = 0;
  size_t headerSent_ = 0;
  size_t remaining_ = 0;
  uint32_t ticks_ = 0;
  uint32_t blockedTicks_ = 0;
};
