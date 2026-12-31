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

/** Правила таймеров сети и контроля достоверности измерений WiFi Sensor. */

#pragma once
#include <stdint.h>

namespace Reliability {
constexpr uint32_t idleLimit = 300000; /**< Простой точки настройки, мс. */
constexpr uint32_t hardLimit = 900000; /**< Предельный сеанс точки, мс. */
constexpr uint32_t confirmLimit = 120000; /**< Интервал подтверждения после получения IP, мс. */

/**
 * @brief Вычисляет остаток таймера с учётом переполнения millis().
 * @param elapsed Прошедший интервал, мс.
 * @param limit Допустимый интервал, мс.
 * @return Остаток в мс или ноль после истечения.
 */
inline uint32_t remaining(uint32_t elapsed, uint32_t limit) {
  return elapsed >= limit ? 0 : limit - elapsed;
}

/**
 * @brief Ограничивает время работы открытой точки двумя независимыми таймерами.
 * @param age Время с запуска точки, мс.
 * @param idle Время без действий пользователя, мс.
 * @return Время до закрытия, мс.
 */
inline uint32_t apRemaining(uint32_t age, uint32_t idle) {
  const uint32_t hard = remaining(age, hardLimit);
  const uint32_t soft = remaining(idle, idleLimit);
  return hard < soft ? hard : soft;
}

/** Этапы восстановления соединения без сброса всего устройства. */
enum class Retry {
  Wait, /**< Штатное восстановление драйвером. */
  Connect, /**< Повторное подключение. */
  Station, /**< Повторное применение адресации. */
  Radio /**< Перезапуск радиомодуля. */
};

/**
 * @brief Выбирает следующую ступень восстановления Wi-Fi.
 * @param elapsed Длительность отсутствия связи, мс.
 * @param previous Последняя выполненная ступень.
 * @return Действие для основного цикла.
 */
inline Retry recovery(uint32_t elapsed, Retry previous) {
  if (elapsed >= 300000) return Retry::Radio;
  if (elapsed >= 120000 && previous != Retry::Station) return Retry::Station;
  if (elapsed >= 30000 && previous == Retry::Wait) return Retry::Connect;
  return Retry::Wait;
}
}
