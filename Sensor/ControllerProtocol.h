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

/** Параметры обмена с контроллером и статистика запросов HTTP. */

#pragma once
#include <Arduino.h>

namespace ControllerProtocol {
/** Настройки подключения и периодичности отправки измерений. */
struct Config {
  char host[64]; /**< Имя узла или IP-адрес контроллера. */
  char login[33]; /**< Имя пользователя HTTP Basic. */
  char password[65]; /**< Пароль HTTP Basic. */
  uint16_t port; /**< TCP-порт контроллера. */
  uint16_t sensorId; /**< Номер датчика в команде set_sensorIP. */
  uint16_t intervalSeconds; /**< Минимальный интервал между попытками, с. */
  bool enabled; /**< Разрешение передачи измерений. */
};

/** Счётчики текущей конфигурации и результат последнего обмена. */
struct Stats {
  uint32_t attempts; /**< Число заданий, принятых очередью. */
  uint32_t sent; /**< Число отправок с кодом HTTP 2xx. */
  uint32_t failures; /**< Число неудачных отправок температуры. */
  uint32_t statusOk; /**< Число разобранных ответов get_infoESP. */
  uint32_t statusFailures; /**< Число ошибок запроса или разбора состояния. */
  uint32_t lastSentSeconds; /**< Время обработки последней успешной отправки, с от запуска. */
  uint32_t lastTry; /**< Постановка последнего задания, с от запуска. */
  uint32_t lastStatus; /**< Последний полный ответ состояния, с от запуска. */
  uint32_t lastErrorAt; /**< Последний сбой обмена, с от запуска. */
  int lastHttp; /**< Код HTTP отправки или 0 без корректного ответа. */
  int statusHttp; /**< Код HTTP чтения состояния или 0 без ответа. */
  char error[80]; /**< Текст ошибки отправки, пустая строка при успехе. */
  char statusError[80]; /**< Текст ошибки чтения состояния. */
  char info[10][32]; /**< Строки get_infoESP по номеру поля протокола, до 31 байта на поле. */
  bool hasInfo; /**< Получен хотя бы один полный набор полей. */
};

/**
 * @brief Задаёт начальные параметры контроллера.
 * @return Конфигурация с отключённой передачей.
 */
Config defaults();
/** @brief Создаёт очереди и запускает задачу обмена с контроллером. */
void begin();
/**
 * @brief Принимает результат и планирует отправку без ожидания сети.
 * @param config Настройки передачи.
 * @param temperature Усреднённое показание, °C.
 * @param connected Наличие связи с роутером.
 * @param uptime Время работы, с.
 */
void tick(const Config& config, float temperature, bool connected, uint32_t uptime);
/**
 * @brief Забирает результат отправки температуры для световой индикации.
 * @param success true при ответе HTTP 2xx.
 * @return true, если получен новый результат текущего сеанса.
 */
bool takeSendIndication(bool& success);
/**
 * @brief Предоставляет статистику для экрана и веб-интерфейса.
 * @return Ссылка на счётчики, обновляемые в основном цикле.
 */
const Stats& stats();
/** @brief Начинает новый сеанс после смены настроек, сохраняя общие счётчики. */
void newSession();
/** @brief Обнуляет статистику по запросу пользователя. */
void clearStats();
/**
 * @brief Возвращает общие счётчики всех сеансов.
 * @return Статистика с запуска или явного сброса.
 */
const Stats& totals();
}
