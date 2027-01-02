#pragma once

#include <WebServer.h>
#include <atomic>
#include <cerrno>
#include <strings.h>
#include <lwip/sockets.h>

class ConcurrentWebServer : public WebServer {
public:
  using WebServer::WebServer;

  void handleClient() override {
    for (auto& slot : slots_) {
      if (slot.state == State::Detached && slot.finished.load()) release(slot);
    }

    for (auto& slot : slots_) {
      if (slot.state != State::Free) continue;
      NetworkClient client = _server.accept();
      if (client.fd() < 0) break;
      slot.client = client;
      slot.state = State::Reading;
      slot.lastProgress = millis();
    }

    // Application handlers still run on the firmware loop, one at a time.
    // Waiting for a request or TCP window on a socket never waits on the loop.
    for (auto& slot : slots_) {
      if (slot.state == State::Reading) receive(slot);
      if (slot.state == State::Writing) transmit(slot);
    }
  }

  std::atomic<bool>& completionFlag() {
    return current_->finished;
  }

  void detachCurrent() {
    current_->state = State::Detached;
    current_->client = NetworkClient();
  }

protected:
  size_t _currentClientWrite(const char* data, size_t length) override {
    if (!current_->failed && current_->response.concat(data, length)) return length;
    current_->failed = true;
    return 0;
  }

  size_t _currentClientWrite_P(PGM_P data, size_t length) override {
    return _currentClientWrite(data, length);
  }

private:
  static constexpr size_t requestLimit_ = 4096;
  enum class State { Free, Reading, Writing, Detached };

  struct Slot {
    NetworkClient client;
    char request[requestLimit_ + 1];
    String response;
    size_t received = 0;
    size_t sent = 0;
    uint32_t lastProgress = 0;
    State state = State::Free;
    std::atomic<bool> finished{false};
    bool failed = false;
  };

  class BufferedRequest : public NetworkClient {
  public:
    BufferedRequest(const char* data, size_t length) : data_(data), length_(length) {
      setTimeout(0);
    }
    int available() override { return length_; }
    int peek() override { return length_ ? static_cast<uint8_t>(*data_) : -1; }
    int read() override {
      if (!length_) return -1;
      --length_;
      return static_cast<uint8_t>(*data_++);
    }
    size_t readBytes(char* buffer, size_t length) override {
      const size_t count = min(length_, length);
      memcpy(buffer, data_, count);
      data_ += count;
      length_ -= count;
      return count;
    }
  private:
    const char* data_;
    size_t length_;
  };

  static void release(Slot& slot) {
    slot.client.stop();
    slot.response = String();
    slot.received = 0;
    slot.sent = 0;
    slot.failed = false;
    slot.finished.store(false);
    slot.state = State::Free;
  }

  static void reject(Slot& slot, const char* response) {
    slot.response = response;
    slot.lastProgress = millis();
    slot.state = State::Writing;
  }

  // Return the size of one complete request, zero while incomplete, or -1 for
  // unsupported framing. The existing handlers use fixed-length URL-encoded forms.
  static int requestSize(const Slot& slot) {
    const char* end = strstr(slot.request, "\r\n\r\n");
    if (!end) return 0;
    const char* line = strstr(slot.request, "\r\n") + 2;
    size_t body = 0;
    bool hasLength = false;
    while (line < end) {
      const char* next = strstr(line, "\r\n");
      const char* colon = static_cast<const char*>(memchr(line, ':', next - line));
      if (!colon || colon == line) return -1;
      for (const char* p = line; p < colon; ++p) {
        if (*p <= ' ' || *p == 127) return -1;
      }
      const size_t nameLength = colon - line;
      const char* value = colon + 1;
      while (value < next && (*value == ' ' || *value == '\t')) ++value;
      if (nameLength == 14 && strncasecmp(line, "Content-Length", nameLength) == 0) {
        if (hasLength || value == next) return -1;
        hasLength = true;
        while (value < next && *value >= '0' && *value <= '9') {
          body = body * 10 + (*value++ - '0');
          if (body > requestLimit_) return requestLimit_ + 1;
        }
        while (value < next && (*value == ' ' || *value == '\t')) ++value;
        if (value != next) return -1;
      } else if ((nameLength == 17 && strncasecmp(line, "Transfer-Encoding", nameLength) == 0) ||
                 (nameLength == 6 && strncasecmp(line, "Expect", nameLength) == 0) ||
                 (nameLength == 12 && strncasecmp(line, "Content-Type", nameLength) == 0 &&
                  next - value >= 10 && strncasecmp(value, "multipart/", 10) == 0)) {
        return -1;
      }
      line = next + 2;
    }
    return (end - slot.request) + 4 + body;
  }

  static bool retryable() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR || errno == ENOBUFS;
  }

  void receive(Slot& slot) {
    if (millis() - slot.lastProgress >= 5000) {
      release(slot);
      return;
    }
    const int count = recv(slot.client.fd(), slot.request + slot.received,
                           requestLimit_ - slot.received, MSG_DONTWAIT);
    if (count <= 0) {
      if (count == 0 || !retryable()) release(slot);
      return;
    }
    if (memchr(slot.request + slot.received, 0, count)) {
      reject(slot, "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
      return;
    }
    slot.received += count;
    slot.request[slot.received] = '\0';
    const int length = requestSize(slot);
    if (length < 0) {
      reject(slot, "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (length > requestLimit_ || (!length && slot.received == requestLimit_)) {
      reject(slot, "HTTP/1.1 413 Content Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    } else if (length && slot.received >= static_cast<size_t>(length)) {
      dispatch(slot, length);
    }
  }

  void dispatch(Slot& slot, size_t length) {
    BufferedRequest request(slot.request, length);
    current_ = &slot;
    _currentClient = slot.client;
    _responseHeaders = String();
    _contentLength = CONTENT_LENGTH_NOT_SET;
    if (_parseRequest(request)) _handleRequest();
    _currentClient = NetworkClient();
    _currentUpload.reset();
    _currentRaw.reset();
    current_ = nullptr;

    if (slot.state == State::Detached) return;
    if (slot.failed || !slot.response.length()) {
      release(slot);
      return;
    }
    slot.lastProgress = millis();
    slot.state = State::Writing;
  }

  static void transmit(Slot& slot) {
    if (millis() - slot.lastProgress >= 5000) {
      release(slot);
      return;
    }
    const size_t length = min(static_cast<size_t>(4096), slot.response.length() - slot.sent);
    const int count = ::send(slot.client.fd(), slot.response.c_str() + slot.sent, length, MSG_DONTWAIT);
    if (count <= 0) {
      if (count == 0 || !retryable()) release(slot);
      return;
    }
    slot.lastProgress = millis();
    slot.sent += count;
    if (slot.sent == slot.response.length()) release(slot);
  }

  Slot slots_[3];
  Slot* current_ = nullptr;
};
