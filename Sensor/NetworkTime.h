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

/** Настройки SNTP, запуск синхронизации и местное время для веб-интерфейса. */

#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <esp_sntp.h>
#include <atomic>
#include <time.h>
#include <esp_timer.h>

namespace NetworkTime {
/** Параметры синхронизации часов, сохраняемые в NVS. */
struct Config {
  uint8_t enabled = 1; /**< Разрешение синхронизации, 0 или 1. */
  int8_t hours = 3; /**< Смещение относительно UTC, от −12 до +14 ч. */
  char host[128] = "pool.ntp.org"; /**< Доменное имя или IPv4 сервера времени. */
};
constexpr uint32_t intervalMs = 6UL * 60 * 60 * 1000; /**< Период повторной синхронизации, мс. */
static Config config; /**< Активные настройки и постоянный буфер имени сервера. */
static bool running = false; /**< Клиент SNTP запущен. */
static std::atomic<uint32_t> successes{0}; /**< Подтверждённые синхронизации SNTP. */
static std::atomic<uint32_t> lastSync{0}; /**< Время последней коррекции, с от запуска. */
static uint32_t observed; /**< Обработанные основным циклом ответы SNTP. */
static uint32_t previousCount; /**< Счётчик ответов перед очередным запросом. */
static uint32_t attemptedAt; /**< Момент начала цикла ожидания SNTP, с от запуска. */
static uint32_t attempts; /**< Число циклов синхронизации, включая ручные. */
static uint32_t timeouts; /**< Число циклов без ответа за 60 с. */
static bool expired; /**< Тайм-аут текущего цикла уже учтён. */

/**
 * @brief Читает монотонное время независимо от коррекций SNTP.
 * @return Секунды от запуска.
 */
inline uint32_t seconds() { return esp_timer_get_time() / 1000000ULL; }

/**
 * @brief Проверяет наличие установленного времени даже при выключенном SNTP.
 * @return true после первой коррекции часов.
 */
inline bool synced() { return successes.load() != 0; }

/**
 * @brief Проверяет давность последнего подтверждения сервера.
 * @return true через сутки без успешной синхронизации.
 */
inline bool stale() {
  const uint32_t sync = lastSync.load();
  return config.enabled && seconds() - sync >= 86400;
}

/**
 * @brief Проверяет ожидание ответа на запрос текущего цикла.
 * @return true до первого ответа с момента запуска цикла.
 */
inline bool pending() { return running && successes.load() == previousCount; }

/** @brief Отмечает начало периода ожидания, не сбрасывая часы. */
inline void startCycle() {
  observed = previousCount = successes.load();
  attemptedAt = seconds();
  expired = false;
  ++attempts;
}

/**
 * @brief Проверяет длину и символы меток имени либо числовой адрес IPv4.
 * @param host Адрес NTP-сервера.
 * @return true при допустимой записи адреса.
 */
inline bool validHost(const String& host) {
  if (!host.length() || host.length() >= sizeof(config.host)) return false;
  size_t label = 0;
  bool numeric = true;
  char previous = 0;
  for (char c : host) {
    if (c == '.') {
      if (!label || previous == '-') return false;
      label = 0;
    } else {
      if (c < '0' || c > '9') numeric = false;
      if (!(isalnum((unsigned char)c) || (c == '-' && label)) || ++label > 63) return false;
    }
    previous = c;
  }
  if (!label || previous == '-') return false;
  IPAddress ip;
  return !numeric || (ip.fromString(host) && ip[0] > 0 && ip[0] < 224);
}

/**
 * @brief Заменяет настройки только при корректном размере и содержимом записи.
 * @param storage Открытое хранилище параметров.
 * @return false при повреждении существующей записи.
 */
inline bool load(Preferences& storage) {
  if (!storage.isKey("ntp")) return true;
  Config saved;
  if (storage.getBytesLength("ntp") == sizeof(saved) &&
      storage.getBytes("ntp", &saved, sizeof(saved)) == sizeof(saved) &&
      saved.enabled <= 1 && saved.hours >= -12 && saved.hours <= 14 &&
      !saved.host[sizeof(saved.host)-1] && validHost(saved.host)) {
    config = saved;
    return true;
  }
  return false;
}

/** @brief Останавливает клиент SNTP без сброса системных часов. */
inline void stop() {
  if (running) esp_sntp_stop();
  running = false;
}

/**
 * @brief Запускает или останавливает синхронизацию по состоянию сети и настройкам.
 * @param online Есть соединение с роутером.
 */
inline void tick(bool online) {
  if (!online || !config.enabled) {
    if (running) stop();
    return;
  }
  if (running) {
    // Считаем циклы клиента, внутренние повторы UDP остаются задачей SNTP.
    const uint32_t count = successes.load();
    if (count != observed) {
      // Плановый ответ мог прийти до первого прохода loop на границе периода.
      if (observed != previousCount) {
        ++attempts;
        attemptedAt = lastSync.load();
      }
      observed = count;
    }
    const uint32_t now = seconds();
    const uint32_t sync = lastSync.load();
    if (!pending() && now >= sync && now - sync >= intervalMs / 1000 && !expired) startCycle();
    if (pending() && !expired && seconds() - attemptedAt >= 60) {
      expired = true;
      ++timeouts;
    }
    if (!pending()) expired = false;
    return;
  }
  startCycle();
  esp_sntp_set_sync_interval(intervalMs);
  /** @brief Из задачи SNTP сообщает основному циклу о синхронизации часов. */
  esp_sntp_set_time_sync_notification_cb([](struct timeval*) {
    lastSync.store(seconds());
    ++successes;
  });
  // SNTP хранит указатель на имя сервера до остановки клиента.
  configTime(config.hours * 3600L, 0, config.host);
  running = true;
}

/**
 * @brief Форматирует состояние синхронизации для страницы настроек.
 * @return Сообщение об ожидании, отключении или местное время.
 */
inline String status() {
  if (!synced()) {
    if (!config.enabled) return "Синхронизация выключена";
    if (!running) return "Ожидание Wi-Fi";
    return stale() ? "Нет синхронизации более суток" : expired ? "Нет ответа NTP, повторяем запросы" : "Ожидание ответа NTP";
  }
  const time_t now = time(nullptr);
  struct tm local{};
  localtime_r(&now, &local);
  char stamp[24]; /**< Буфер даты и времени с точностью до секунды. */
  strftime(stamp, sizeof(stamp), "%d.%m.%Y %H:%M:%S", &local);
  String result = String("Местное время — ") + stamp;
  if (!config.enabled) return result + " · NTP выключен";
  if (stale()) return result + " · нет синхронизации более суток";
  if (!running) return result + " · ожидание Wi-Fi";
  if (pending()) return result + (expired ? " · нет ответа" : " · ожидание NTP");
  return result + " · синхр. " + String((seconds() - lastSync.load()) / 60) + " мин назад";
}
}
