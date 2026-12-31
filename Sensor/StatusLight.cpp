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

/** Управление RGB-светодиодом Waveshare по GPIO38. */

#include "StatusLight.h"
#include <Arduino.h>

namespace StatusLight {
namespace {
constexpr uint8_t rgbPin = 38; /**< GPIO RGB-светодиода платы Waveshare. */
constexpr uint32_t flashMs = 500; /**< Длительность вспышки, мс. */
constexpr uint8_t intensity = 96; /**< Яркость активного канала, от 0 до 255. */
uint32_t startedAt; /**< Момент включения вспышки, мс от запуска. */
bool active; /**< Светодиод сейчас включён. */
}

/** @brief Выключает светодиод после подачи питания. */
void begin() {
  neopixelWrite(rgbPin, 0, 0, 0);
  active = false;
}

/** @brief Включает зелёный или красный канал и перезапускает таймер. */
void flash(bool success) {
  // На светодиоде платы красный и зелёный каналы отображаются в обратном порядке.
  neopixelWrite(rgbPin, success ? intensity : 0, success ? 0 : intensity, 0);
  startedAt = millis();
  active = true;
  Serial.printf("RGB: %s, %lu ms\n", success ? "green" : "red", (unsigned long)flashMs);
}

/** @brief Гасит светодиод по таймеру или при отключении индикации. */
void tick(bool enabled) {
  if (active && (!enabled || millis() - startedAt >= flashMs)) {
    neopixelWrite(rgbPin, 0, 0, 0);
    active = false;
  }
}
}
