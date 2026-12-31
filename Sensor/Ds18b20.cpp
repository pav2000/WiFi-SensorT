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

/** Программные временные слоты 1-Wire и проверка данных DS18B20. */

#include "Ds18b20.h"
#include <driver/gpio.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace {
constexpr gpio_num_t dataPin = GPIO_NUM_2; /**< GPIO двунаправленной линии DQ. */
constexpr uint32_t conversionMs = 750; /**< Время преобразования при разрешении 12 бит, мс. */
constexpr uint32_t readingIntervalMs = 5000; /**< Интервал между запусками измерения, мс. */
portMUX_TYPE timingLock = portMUX_INITIALIZER_UNLOCKED; /**< Защита критичных по времени участков 1-Wire от прерываний. */
uint32_t startedAt; /**< Время последней попытки запуска преобразования, мс. */
bool converting; /**< Датчик выполняет преобразование. */
bool firstAttempt; /**< Первый запуск не требует ожидания интервала. */
const char* lastError = "waiting for first conversion"; /**< Диагностика опроса либо nullptr при успехе. */

/** @brief Притягивает линию DQ к земле. */
void low() { gpio_set_level(dataPin, 0); }
/** @brief Отпускает открытый сток для восстановления уровня подтяжкой. */
void releaseLine() { gpio_set_level(dataPin, 1); }
/**
 * @brief Считывает уровень DQ.
 * @return true при высоком уровне.
 */
bool lineHigh() { return gpio_get_level(dataPin) != 0; }
/**
 * @brief Выдерживает задержку внутри слота 1-Wire.
 * @param duration Длительность, мкс.
 */
void waitUs(uint32_t duration) { esp_rom_delay_us(duration); }

/**
 * @brief Формирует сброс шины и проверяет импульс присутствия.
 * @return true при ответе датчика и освобождении линии.
 */
bool resetBus() {
  releaseLine();
  waitUs(5);
  if (!lineHigh()) {
    lastError = "DATA held low";
    return false;
  }
  low();
  waitUs(480);
  // Задержка до выборки импульса присутствия должна оставаться предсказуемой.
  portENTER_CRITICAL(&timingLock);
  releaseLine();
  waitUs(70);
  const bool presence = !lineHigh();
  portEXIT_CRITICAL(&timingLock);
  waitUs(410);
  if (!lineHigh()) {
    lastError = "DATA held low after reset";
    return false;
  }
  if (!presence) lastError = "no presence pulse";
  return presence;
}

/**
 * @brief Передаёт бит длительностью низкого уровня DQ.
 * @param bit Передаваемое значение.
 */
void writeBit(bool bit) {
  portENTER_CRITICAL(&timingLock);
  low();
  waitUs(bit ? 6 : 60);
  releaseLine();
  portEXIT_CRITICAL(&timingLock);
  waitUs(bit ? 64 : 10);
}

/**
 * @brief Открывает слот чтения и опрашивает DQ после отпускания линии.
 * @return Бит ответа датчика.
 */
bool readBit() {
  portENTER_CRITICAL(&timingLock);
  low();
  waitUs(3);
  releaseLine();
  waitUs(9);
  const bool bit = lineHigh();
  portEXIT_CRITICAL(&timingLock);
  waitUs(58);
  return bit;
}

/**
 * @brief Передаёт байт младшим битом вперёд.
 * @param value Код команды или данные.
 */
void writeByte(uint8_t value) {
  for (uint8_t bit = 0; bit < 8; ++bit) writeBit(value & (1 << bit));
}

/**
 * @brief Собирает байт из восьми слотов чтения.
 * @return Принятый байт.
 */
uint8_t readByte() {
  uint8_t value = 0;
  for (uint8_t bit = 0; bit < 8; ++bit) {
    if (readBit()) value |= 1 << bit;
  }
  return value;
}

/**
 * @brief Вычисляет контрольную сумму Dallas 1-Wire.
 * @param bytes Начало проверяемых данных.
 * @param count Число байтов.
 * @return Значение CRC-8.
 */
uint8_t crc8(const uint8_t* bytes, size_t count) {
  uint8_t crc = 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t value = bytes[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      const bool mix = (crc ^ value) & 1;
      crc >>= 1;
      // При обработке от младшего бита полином представлен отражённой маской 0x8C.
      if (mix) crc ^= 0x8C;
      value >>= 1;
    }
  }
  return crc;
}

/**
 * @brief Адресует единственный датчик и запускает преобразование.
 * @return true, если датчик ответил на сброс и команда передана.
 */
bool startConversion() {
  if (!resetBus()) return false;
  // Skip ROM допустим при одном датчике на шине.
  writeByte(0xCC);
  writeByte(0x44);
  return true;
}

/**
 * @brief Проверяет контрольную сумму и диапазон температуры, обновляет диагностику.
 * @return Температура в °C или NAN при ошибке.
 */
float readTemperature() {
  if (!resetBus()) return NAN;
  writeByte(0xCC);
  writeByte(0xBE);
  uint8_t scratchpad[9]; /**< Регистры датчика в порядке чтения, последний байт содержит CRC. */
  for (uint8_t& value : scratchpad) value = readByte();
  // При замыкании после импульса присутствия нулевой пакет тоже даёт верный CRC.
  bool nonzero = false;
  for (uint8_t byte : scratchpad) nonzero |= byte != 0;
  if (!nonzero) {
    lastError = "empty scratchpad";
    return NAN;
  }
  if (crc8(scratchpad, 8) != scratchpad[8]) {
    lastError = "scratchpad CRC mismatch";
    return NAN;
  }
  int16_t raw = static_cast<int16_t>((scratchpad[1] << 8) | scratchpad[0]);
  // Биты 6–5 конфигурации задают разрешение и число недостоверных младших битов.
  const uint8_t resolution = (scratchpad[4] >> 5) & 3;
  raw &= ~((1 << (3 - resolution)) - 1);
  // Знаковое значение регистра выражено в шестнадцатых долях градуса.
  const float value = raw / 16.0f;
  if (value < -55 || value > 125) {
    lastError = "temperature out of range";
    return NAN;
  }
  lastError = nullptr;
  return value;
}

}

/**
 * @brief Читает сохранённое состояние без обращения к шине.
 * @return Строка диагностики или nullptr.
 */
const char* Ds18b20::error() { return lastError; }

/** @brief Настраивает GPIO как вход с открытым стоком и сбрасывает фазу опроса. */
void Ds18b20::begin() {
  gpio_set_level(dataPin, 1);
  gpio_config_t config{};
  config.pin_bit_mask = 1ULL << dataPin;
  config.mode = GPIO_MODE_INPUT_OUTPUT_OD;
  config.pull_up_en = GPIO_PULLUP_ENABLE;
  config.pull_down_en = GPIO_PULLDOWN_DISABLE;
  config.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&config);
  converting = false;
  firstAttempt = true;
}

/**
 * @brief Разносит запуск и чтение по разным проходам основного цикла.
 * @param temperature Результат в °C либо NAN при сбое.
 * @return false во время ожидания, true при обновлении результата.
 */
bool Ds18b20::tick(float& temperature) {
  const uint32_t now = millis();
  if (converting) {
    if (now - startedAt < conversionMs) return false;
    temperature = readTemperature();
    converting = false;
    return true;
  }
  if (!firstAttempt && now - startedAt < readingIntervalMs) return false;
  firstAttempt = false;
  converting = startConversion();
  startedAt = millis();
  if (converting) return false;
  temperature = NAN;
  return true;
}
