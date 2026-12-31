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

/** Неблокирующий опрос одного DS18B20 на шине 1-Wire. */

#pragma once
#include <Arduino.h>

namespace Ds18b20 {
/** @brief Подготавливает вывод данных и первый цикл измерения. */
void begin();
/**
 * @brief Продвигает опрос при каждом вызове из основного цикла.
 * @param temperature Новое показание в °C или NAN при ошибке.
 * @return true при готовности результата, включая ошибку.
 */
bool tick(float& temperature);
/**
 * @brief Предоставляет диагностику последней операции.
 * @return Текст состояния либо nullptr после успешного чтения.
 */
const char* error();
}
