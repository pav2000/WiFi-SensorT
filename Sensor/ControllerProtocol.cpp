/*
 * Copyright (c) 2016-2026 by Pavel Panfilov <firstlast2007@gmail.com>  telegram @pav20000
 * "WiFi Sensor" удаленный датчик температуры на базе ESP32-S3.
 * This file is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 3.0 of the License, or (at your option) any later version.
 *
 * This file is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.See the
 * GNU General Public License for more details.
 */

/** Фоновая отправка set_sensorIP и чтение get_infoESP через HTTP Basic. */

#include "ControllerProtocol.h"
#include <atomic>
#include <esp_timer.h>
#include <WiFi.h>
#include <mbedtls/base64.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

namespace ControllerProtocol {
namespace {
/** Снимок параметров одной отправки для фоновой задачи. */
struct Job {
  uint32_t generation; /**< Номер сеанса в момент отправки задания. */
  Config config; /**< Копия настроек на момент постановки в очередь. */
  float temperature; /**< Температура, °C. */
  int rssi; /**< Уровень сигнала Wi-Fi, дБм. */
  uint32_t sequence; /**< Номер следующей успешной отправки. */
};
/** Ответ фоновой задачи для обновления статистики в основном цикле. */
struct Result {
  uint32_t generation; /**< Сеанс, к которому относится ответ. */
  uint32_t sendAt; /**< Завершение запроса передачи, с от запуска. */
  uint32_t statusAt; /**< Завершение запроса состояния, с от запуска. */
  int sendHttp; /**< Код HTTP запроса set_sensorIP или 0 при сбое обмена. */
  int statusHttp; /**< Код HTTP запроса get_infoESP или 0 без ответа. */
  bool sent; /**< Контроллер вернул HTTP 2xx на отправку. */
  bool statusOk; /**< Все поля состояния успешно разобраны. */
  char error[80]; /**< Сообщение об ошибке передачи. */
  char statusError[80]; /**< Сообщение об ошибке чтения состояния. */
  char info[10][32]; /**< Строки get_infoESP по номеру поля протокола, до 31 байта на поле. */
};
/** Результат отправки до завершения запроса состояния контроллера. */
struct SendIndication {
  uint32_t generation; /**< Сеанс отправки. */
  bool success; /**< Контроллер вернул HTTP 2xx. */
};
QueueHandle_t jobs; /**< Очередь одного задания от основного цикла. */
QueueHandle_t results; /**< Очередь одного результата от сетевой задачи. */
QueueHandle_t indications; /**< Последний результат отправки для светодиода. */
std::atomic<uint32_t> generation{0}; /**< Идентификатор действующей конфигурации. */
Stats all{}; /**< Суммарные счётчики с запуска или ручного сброса. */
uint32_t sequence; /**< Число подтверждённых передач для нумерации пакетов. */
Stats counters{}; /**< Статистика, изменяемая только основным циклом. */
bool busy; /**< Задание передано, результат ещё не получен. */
uint32_t lastAttempt; /**< Время постановки последнего задания, мс. */
bool attempted; /**< Была хотя бы одна попытка, интервал уже нужно учитывать. */

/**
 * @brief Копирует сообщение с ограничением длины.
 * @param out Приёмный буфер.
 * @param size Ёмкость буфера, байт.
 * @param text Исходное сообщение.
 */
void message(char* out, size_t size, const char* text) {
  strlcpy(out, text, size);
}

/**
 * @brief Выполняет HTTP GET и разбирает статус ответа.
 * @param config Адрес и параметры авторизации.
 * @param path Путь запроса с командой.
 * @param body Тело ответа при успехе.
 * @param error Буфер диагностики на 80 байт.
 * @return Код HTTP либо 0 при сбое транспорта или формата.
 */
int request(const Config& config, const String& path, String& body, char* error) {
  WiFiClient client;
  if (!client.connect(config.host, config.port, 2500)) {
    message(error, 80, "Нет TCP-соединения");
    return 0;
  }
  // В HTTP Basic кодируется вся пара логин и пароль с разделителем.
  char credentials[100];
  snprintf(credentials, sizeof(credentials), "%s:%s", config.login, config.password);
  unsigned char encoded[140];
  size_t encodedLength = 0;
  if (mbedtls_base64_encode(encoded, sizeof(encoded) - 1, &encodedLength,
      reinterpret_cast<const unsigned char*>(credentials), strlen(credentials)) != 0) {
    client.stop();
    message(error, 80, "Ошибка кодирования авторизации");
    return 0;
  }
  encoded[encodedLength] = 0;
  String header = "GET " + path + " HTTP/1.0\r\nHost: " + config.host +
      ":" + String(config.port) + "\r\nAuthorization: Basic " +
      reinterpret_cast<const char*>(encoded) + "\r\nConnection: close\r\n\r\n";
  if (client.print(header) != header.length()) {
    client.stop();
    message(error, 80, "Ошибка записи запроса");
    return 0;
  }
  String response;
  response.reserve(1024);
  const uint32_t started = millis();
  // Ограничиваем время ожидания и объём ответа в памяти ESP32.
  while (millis() - started < 5000 && response.length() < 8192) {
    while (client.available() && response.length() < 8192) {
      response += char(client.read());
    }
    if (!client.connected() && !client.available()) break;
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  client.stop();
  const int separator = response.indexOf("\r\n\r\n");
  const int space = response.indexOf(' ');
  if (!response.startsWith("HTTP/") || space < 0 || separator < 0) {
    message(error, 80, "Нет корректного HTTP-ответа");
    return 0;
  }
  const int code = response.substring(space + 1, space + 4).toInt();
  if (code < 200 || code >= 300) {
    snprintf(error, 80, "HTTP %d", code);
    return code;
  }
  body = response.substring(separator + 4);
  error[0] = 0;
  return code;
}

/**
 * @brief Разбирает десять полей между маркером команды и концом ответа.
 * @param body Тело HTTP-ответа.
 * @param info Строки в порядке следования полей.
 * @return true при наличии всех десяти полей.
 */
bool parseInfo(const String& body, char info[10][32]) {
  const char marker[] = "&get_infoESP=";
  int start = body.indexOf(marker);
  if (start < 0) return false;
  start += sizeof(marker) - 1;
  const int end = body.indexOf(";&&", start);
  if (end < 0) return false;
  String fields = body.substring(start, end);
  int pos = 0;
  for (int i = 0; i < 10; ++i) {
    int next = fields.indexOf(';', pos);
    if (next < 0) next = fields.length();
    if (i < 9 && next == int(fields.length())) return false;
    String field = fields.substring(pos, next);
    field.trim();
    field.toCharArray(info[i], 32);
    pos = next + 1;
  }
  return true;
}

/** @brief Ожидает задания FreeRTOS и возвращает результаты через очередь. Аргумент задачи не используется. */
void worker(void*) {
  Job job;
  for (;;) {
    if (xQueueReceive(jobs, &job, portMAX_DELAY) != pdTRUE) continue;
    Result result{};
    result.generation = job.generation;
    if (job.generation != generation.load()) {
      xQueueSend(results, &result, portMAX_DELAY);
      continue;
    }
    // Порядок полей протокола — номер, температура, RSSI, фиксированный ноль и счётчик.
    String path = "/&set_sensorIP(" + String(job.config.sensorId) + ":" +
        String(job.temperature, 2) + ":" + String(job.rssi) + ":0:" +
        String(job.sequence) + ")&&";
    String body;
    result.sendHttp = request(job.config, path, body, result.error);
    result.sendAt = esp_timer_get_time() / 1000000ULL;
    result.sent = result.sendHttp >= 200 && result.sendHttp < 300;
    // Передаём событие сразу, даже если чтение состояния займёт несколько секунд.
    const SendIndication indication{job.generation, result.sent};
    xQueueOverwrite(indications, &indication);
    // Состояние запрашивается только после подтверждения отправки.
    if (result.sent && job.generation == generation.load()) {
      body = "";
      result.statusHttp = request(job.config, "/&get_infoESP&&", body, result.statusError);
      result.statusAt = esp_timer_get_time() / 1000000ULL;
      if (result.statusHttp >= 200 && result.statusHttp < 300) {
        result.statusOk = parseInfo(body, result.info);
        if (!result.statusOk) message(result.statusError, sizeof(result.statusError), "Нет корректного get_infoESP");
      }
    }
    xQueueSend(results, &result, portMAX_DELAY);
  }
}
}

/**
 * @brief Инициализирует порт, номер датчика, период и логин.
 * @return Настройки без адреса, пароля и разрешения передачи.
 */
Config defaults() {
  Config config{};
  config.port = 25401;
  config.sensorId = 1;
  config.intervalSeconds = 30;
  strlcpy(config.login, "admin", sizeof(config.login));
  return config;
}

/** @brief Запускает задачу FreeRTOS, при сбое освобождает очереди и сохраняет ошибку. */
void begin() {
  jobs = xQueueCreate(1, sizeof(Job));
  results = xQueueCreate(1, sizeof(Result));
  indications = xQueueCreate(1, sizeof(SendIndication));
  if (!jobs || !results || !indications || xTaskCreate(worker, "controller", 8192, nullptr, 1, nullptr) != pdPASS) {
    if (jobs) vQueueDelete(jobs);
    if (results) vQueueDelete(results);
    if (indications) vQueueDelete(indications);
    jobs = results = indications = nullptr;
    message(counters.error, sizeof(counters.error), "Не удалось запустить задачу передачи");
  }
}

/**
 * @brief Забирает событие отправки текущего сеанса без ожидания сети.
 * @param success Результат HTTP-отправки.
 * @return true при наличии актуального события.
 */
bool takeSendIndication(bool& success) {
  SendIndication indication{};
  if (!indications || xQueueReceive(indications, &indication, 0) != pdTRUE ||
      indication.generation != generation.load()) return false;
  success = indication.success;
  return true;
}

/**
 * @brief Обновляет счётчики, исключает параллельные задания и выдерживает интервал.
 * @param config Настройки передачи.
 * @param temperature Усреднённое показание, °C.
 * @param connected Наличие связи с роутером.
 * @param uptime Время работы, с.
 */
void tick(const Config& config, float temperature, bool connected, uint32_t uptime) {
  if (!jobs || !results) return;
  Result result;
  if (busy && xQueueReceive(results, &result, 0) == pdTRUE) {
    busy = false;
    // Старое задание освобождает очередь, но не меняет связь нового сеанса.
    if (result.generation != generation.load()) return;
    counters.hasInfo = result.statusOk;
    counters.lastHttp = result.sendHttp;
    counters.statusHttp = result.statusHttp;
    memcpy(counters.error, result.error, sizeof(counters.error));
    memcpy(counters.statusError, result.statusError, sizeof(counters.statusError));
    if (result.sent) {
      ++counters.sent;
      ++all.sent;
      ++sequence;
      counters.lastSentSeconds = result.sendAt;
      if (result.statusOk) {
        ++counters.statusOk;
        ++all.statusOk;
        counters.lastStatus = result.statusAt;
        memcpy(counters.info, result.info, sizeof(counters.info));
        counters.hasInfo = true;
      } else {
        ++counters.statusFailures;
        ++all.statusFailures;
        counters.lastErrorAt = result.statusAt;
      }
    } else {
      ++counters.failures;
      ++all.failures;
      counters.lastErrorAt = result.sendAt;
    }
  }
  if (!config.enabled || !config.host[0] || !config.sensorId || !connected ||
      !isfinite(temperature) || busy) return;
  const uint32_t now = millis();
  if (attempted && now - lastAttempt < uint32_t(config.intervalSeconds) * 1000UL) return;
  // Неудачная попытка не увеличивает порядковый номер измерения.
  Job job{generation.load(), config, temperature, WiFi.RSSI(), sequence + 1};
  if (xQueueSend(jobs, &job, 0) == pdTRUE) {
    busy = attempted = true;
    lastAttempt = now;
    ++counters.attempts;
    ++all.attempts;
    counters.lastTry = uptime;
  }
}

/**
 * @brief Возвращает текущее состояние без копирования строк.
 * @return Ссылка на статистику модуля.
 */
const Stats& stats() { return counters; }

/** @brief Аннулирует старые результаты и снимает задержку первой отправки. */
void newSession() {
  ++generation;
  counters = {};
  attempted = false;
  if (!jobs) message(counters.error, sizeof(counters.error), "Не удалось запустить задачу передачи");
}

/** @brief Очищает оба набора счётчиков, сохраняя номер пакета протокола. */
void clearStats() {
  all = {};
  newSession();
}

/**
 * @brief Читает накопленные счётчики без копирования.
 * @return Ссылка на статистику всех сеансов.
 */
const Stats& totals() { return all; }
}
