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

/** Световая индикация результата передачи на RGB-светодиоде платы. */

#pragma once

namespace StatusLight {
/** @brief Выключает RGB-светодиод при запуске. */
void begin();
/**
 * @brief Показывает короткую вспышку результата отправки.
 * @param success true при успешной отправке.
 */
void flash(bool success);
/**
 * @brief Обслуживает таймер вспышки без задержки основного цикла.
 * @param enabled Разрешена ли индикация.
 */
void tick(bool enabled);
}
