#pragma once

#include <Arduino.h>
#include <NetworkClient.h>
#include <atomic>
#include <errno.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include <memory>
#include <new>

class NetworkSpeedTest {
public:
  enum class StartResult { Started, Busy, Unavailable };

  bool begin() {
    return xTaskCreate(workerEntry, "speedtest", 4096, this, 1, &worker_) == pdPASS;
  }

  StartResult start(const NetworkClient& client, uint32_t now, bool disablePowerSave,
                    size_t chunkBytes, std::atomic<bool>& finished) {
    if (!worker_) return StartResult::Unavailable;
    if (busy_.exchange(true)) return StartResult::Busy;
    if (chunkBytes > sizeof(buffer_)) {
      largerBuffer_.reset(new (std::nothrow) uint8_t[chunkBytes]);
      if (!largerBuffer_) {
        busy_.store(false);
        return StartResult::Unavailable;
      }
    }
    if (esp_wifi_get_ps(&previousPowerSave_) != ESP_OK) {
      largerBuffer_.reset();
      busy_.store(false);
      return StartResult::Unavailable;
    }
    if (disablePowerSave && previousPowerSave_ != WIFI_PS_NONE) {
      if (esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK) {
        largerBuffer_.reset();
        busy_.store(false);
        return StartResult::Unavailable;
      }
      restorePending_ = true;
    }

    const wifi_ps_type_t mode = disablePowerSave ? WIFI_PS_NONE : previousPowerSave_;
    headerLength_ = snprintf(header_, sizeof(header_),
                             "HTTP/1.1 200 OK\r\n"
                             "Content-Type: application/octet-stream\r\n"
                             "Content-Length: %lu\r\n"
                             "Cache-Control: no-store\r\n"
                             "X-WiFi-Power-Save: %s\r\n"
                             "X-Speedtest-Chunk-Bytes: %lu\r\n"
                             "Connection: close\r\n\r\n",
                             static_cast<unsigned long>(contentLength_), powerSaveName(mode),
                             static_cast<unsigned long>(chunkBytes));
    client_ = client; // Keep the socket alive after WebServer releases its reference.
    finished_ = &finished;
    chunkBytes_ = chunkBytes;
    startedAt_ = now;
    xTaskNotifyGive(worker_);
    return StartResult::Started;
  }

private:
  static void workerEntry(void* instance) {
    auto& test = *static_cast<NetworkSpeedTest*>(instance);
    for (;;) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      test.transfer();
      test.largerBuffer_.reset();
      test.finished_->store(true);
      test.busy_.store(false);
    }
  }

  void transfer() {
    const int socket = client_.fd();
    uint8_t* const buffer = largerBuffer_ ? largerBuffer_.get() : buffer_;
    esp_fill_random(buffer, chunkBytes_);
    uint32_t lastProgressAt = startedAt_;
    size_t headerSent = 0;
    size_t remaining = contentLength_;
    unsigned waits = 0;
    unsigned writes = 0;
    bool waitWritable = false;
    while (remaining && millis() - startedAt_ < 60000 && millis() - lastProgressAt < 8000) {
      if (waitWritable) {
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(socket, &writable);
        timeval timeout{0, 100000};
        const int ready = select(socket + 1, nullptr, &writable, nullptr, &timeout);
        if (ready == 0 || (ready < 0 && errno == EINTR)) continue;
        if (ready < 0) break;
      }

      const size_t headerLeft = headerLength_ - headerSent;
      const void* data = headerLeft ? static_cast<const void*>(header_ + headerSent) : buffer;
      const size_t length = headerLeft ? headerLeft : min(remaining, chunkBytes_);
      const int sent = ::send(socket, data, length, MSG_DONTWAIT);
      if (sent <= 0) {
        if (sent < 0 && errno == EINTR) continue;
        if (sent == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != ENOBUFS)) break;
        ++waits;
        if (waitWritable) vTaskDelay(1);
        waitWritable = true;
        continue;
      }
      lastProgressAt = millis();
      if (headerLeft) headerSent += sent;
      else remaining -= sent;
      waitWritable = static_cast<size_t>(sent) < length;
      if (++writes % 4 == 0) taskYIELD();
    }
    client_.stop();
    const uint32_t elapsed = millis() - startedAt_;
    while (restorePending_) {
      if (esp_wifi_set_ps(previousPowerSave_) == ESP_OK) {
        restorePending_ = false;
        Serial.printf("SPEEDTEST: Wi-Fi power save restored to %s\n", powerSaveName(previousPowerSave_));
      } else {
        vTaskDelay(pdMS_TO_TICKS(250));
      }
    }
    Serial.printf("SPEEDTEST: queued=%lu bytes elapsed=%lu ms writes=%u waits=%u\n",
                  static_cast<unsigned long>(contentLength_ - remaining),
                  static_cast<unsigned long>(elapsed), writes, waits);
  }

  static const char* powerSaveName(wifi_ps_type_t mode) {
    switch (mode) {
      case WIFI_PS_NONE: return "off";
      case WIFI_PS_MIN_MODEM: return "min-modem";
      case WIFI_PS_MAX_MODEM: return "max-modem";
      default: return "unknown";
    }
  }

  static constexpr size_t contentLength_ = 1024 * 1024;

  NetworkClient client_;
  uint8_t buffer_[8192];
  char header_[224];
  size_t headerLength_ = 0;
  size_t chunkBytes_ = 0;
  std::unique_ptr<uint8_t[]> largerBuffer_;
  std::atomic<bool>* finished_ = nullptr;
  wifi_ps_type_t previousPowerSave_ = WIFI_PS_NONE;
  bool restorePending_ = false;
  uint32_t startedAt_ = 0;
  TaskHandle_t worker_ = nullptr;
  std::atomic<bool> busy_{false};
};
