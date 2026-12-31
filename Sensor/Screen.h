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

/** Управление подсветкой и вывод режимов работы на LCD. */

#pragma once
#include <Arduino.h>
#include "TemperatureHistory.h"

namespace Screen {
constexpr uint8_t defaultTimeoutMinutes = 1; /**< Время до выключения подсветки по умолчанию, мин. */
constexpr uint8_t timeoutOptions[] = {0, 1, 3, 5, 10, 15, 30, 60}; /**< Варианты в порядке показа в форме, мин. Ноль оставляет подсветку включённой. */
/**
 * @brief Проверяет допустимость тайм-аута из формы или NVS.
 * @param minutes Выбранная задержка, мин.
 * @return true для одного из предлагаемых значений.
 */
inline bool validTimeout(long minutes) {
  for (uint8_t value : timeoutOptions) {
    if (value == minutes) return true;
  }
  return false;
}
/** @brief Инициализирует дисплей и показывает стартовое изображение при наличии SPI. */
void begin();
/**
 * @brief Проверяет инициализацию шины дисплея.
 * @return true при созданном объекте шины SPI.
 */
bool spiReady();
/**
 * @brief Обновляет индикаторы запуска и обратный отсчёт.
 * @param states Коды проверок SPI, памяти, датчика, Wi-Fi и контроллера.
 * @param message Индекс сообщения самотеста.
 * @param seconds Секунды до перехода, 0 во время проверки.
 */
void selfTest(const int* states,int message,int seconds);
/** @brief Включает подсветку и начинает отсчёт времени активности заново. */
void wake();
/**
 * @brief Задаёт задержку выключения подсветки.
 * @param minutes Интервал в минутах, 0 отключает таймер.
 */
void setTimeoutMinutes(uint8_t minutes);
/** @brief Гасит подсветку по истечении заданного интервала. */
void tick();
/**
 * @brief Показывает параметры подключения к точке настройки.
 * @param mode Заголовок режима.
 * @param address Адрес веб-интерфейса.
 * @param hint Имя сети или подсказка.
 */
void showSetup(const String& mode, const String& address, const String& hint);
/**
 * @brief Выводит текущие показания, график и состояние сети.
 * @param temperature Температура в °C или NAN.
 * @param address IP станции, пустая строка без связи.
 * @param rssi Уровень Wi-Fi, дБм.
 * @param history История измерений.
 * @param now Время работы, с.
 * @param controllerConnected Получено недавнее подтверждение передачи.
 * @param scene Индекс пейзажа и палитры.
 * @param trend Строка изменения температуры за час.
 */
void showReadings(float temperature, const String& address, int32_t rssi,
                  const TemperatureHistory& history, uint32_t now, bool controllerConnected, int scene, const String& trend);
}
