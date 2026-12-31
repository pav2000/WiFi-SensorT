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

/** История температуры для графиков дисплея и веб-интерфейса. */

#pragma once
#include <Arduino.h>

/** Измерение с монотонной меткой времени. */
struct TemperaturePoint {
  uint32_t time; /**< Время работы на момент записи, с. */
  float celsius; /**< Усреднённая температура, °C. */
};

/** Кольцевая история с доступом от старых точек к новым. */
class TemperatureHistory {
public:
  static constexpr bool fastTest = false; /**< Ускоренный интервал для проверки сдвига графика. */
  static constexpr uint32_t intervalSeconds = fastTest ? 10 : 60; /**< Период записи точек, с. */
  static constexpr uint32_t windowSeconds = 120 * intervalSeconds; /**< Длительность видимого окна из 120 интервалов, с. */

  /**
   * @brief Добавляет точку с вытеснением самой старой при заполнении.
   * @param point Измерение с меткой времени.
   */
  void push(TemperaturePoint point) {
    points[next] = point;
    next = (next + 1) % capacity;
    if (count < capacity) ++count;
  }

  /**
   * @brief Определяет заполнение истории.
   * @return Число сохранённых точек.
   */
  size_t size() const { return count; }
  /**
   * @brief Переводит хронологический индекс в физическую позицию кольца.
   * @param index Номер от 0 до size() − 1, ноль соответствует старейшей точке.
   * @return Ссылка на запись в буфере.
   */
  const TemperaturePoint& at(size_t index) const {
    return points[(next + capacity - count + index) % capacity];
  }

private:
  static constexpr size_t capacity = windowSeconds / intervalSeconds + 1; /**< Для обеих границ окна нужна дополнительная точка. */
  TemperaturePoint points[capacity]{}; /**< Точки по физическому индексу кольца. */
  size_t next = 0; /**< Позиция следующей записи. */
  size_t count = 0; /**< Число занятых ячеек. */
};
