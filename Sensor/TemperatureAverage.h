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

/** Скользящее среднее по последним успешным измерениям DS18B20. */

#pragma once
#include <Arduino.h>

/** Кольцевой буфер с изменяемой глубиной усреднения. */
class TemperatureAverage {
public:
  static constexpr uint8_t maxSamples = 10; /**< Максимальное число хранимых отсчётов. */

  /**
   * @brief Добавляет измерение или очищает окно при ошибке датчика.
   * @param reading Новое показание, °C.
   * @param samples Требуемое число отсчётов.
   * @return Обновлённое среднее в °C либо NAN при ошибке.
   */
  float push(float reading, uint8_t samples) {
    if (!isfinite(reading)) {
      count = 0;
      next = 0;
      return NAN;
    }
    readings[next] = reading;
    next = (next + 1) % maxSamples;
    if (count < maxSamples) ++count;
    return value(samples);
  }

  /**
   * @brief Вычисляет среднее по доступной части окна без изменения буфера.
   * @param samples Число последних измерений.
   * @return Средняя температура в °C или NAN для пустого окна.
   */
  float value(uint8_t samples) const {
    if (!count) return NAN;
    const uint8_t used = min(count, min(samples, maxSamples));
    if (!used) return NAN;
    float sum = 0;
    for (uint8_t i = 0; i < used; ++i) {
      // Отсчёт назад начинается с ячейки перед следующей записью.
      sum += readings[(next + maxSamples - 1 - i) % maxSamples];
    }
    return sum / used;
  }

private:
  float readings[maxSamples]{}; /**< Значения в °C по физическому индексу кольца. */
  uint8_t next = 0; /**< Индекс следующей записи. */
  uint8_t count = 0; /**< Число доступных отсчётов. */
};
