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

/** Управление измерениями, экраном и сетевыми режимами WiFi Sensor. */

#include <Arduino.h>
#include <OneButton.h>
#include <Preferences.h>
#include "ConcurrentWebServer.h"
#include "NetworkSpeedTest.h"
#include <WiFi.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <lwip/inet.h>
#include "Screen.h"
#include "StatusLight.h"
#include "Reliability.h"
#include <esp_system.h>
#include "Ds18b20.h"
#include "TemperatureAverage.h"
#include "NetworkTime.h"
#include "Version.h"
#include "WebUi.h"
#include "ControllerProtocol.h"

namespace {
constexpr uint8_t bootPin = 0; /**< GPIO кнопки BOOT с активным низким уровнем. */
constexpr uint32_t setupHoldMs = 1800; /**< Длительность удержания BOOT для запуска точки доступа, мс. */
constexpr uint32_t connectTimeoutMs = 25000; /**< Время ожидания подключения к роутеру, мс. */
constexpr uint32_t setupCloseDelayMs = 60000; /**< Задержка закрытия точки настройки после подключения, мс. */

/** Данные для входа в сеть Wi-Fi. */
struct Credentials {
  char ssid[33]; /**< Имя сети, до 32 байт без завершающего нуля. */
  char password[65]; /**< Пароль домашней сети, пустая строка для открытой сети. */
};

/** Параметры станции Wi-Fi, сохраняемые одним блоком в NVS. */
struct NetworkSettings {
  Credentials credentials; /**< Имя сети и пароль станции. */
  uint32_t address; /**< IPv4 датчика, ноль включает DHCP. */
  uint32_t mask; /**< Маска подсети при статической адресации. */
  uint32_t gateway; /**< IPv4 шлюза по умолчанию. */
  uint32_t dns; /**< IPv4 сервера DNS. */
};

/** Этап проверки и сохранения параметров Wi-Fi. */
enum class SetupState { Idle, /**< Настройка не выполняется. */ Connecting, /**< Проверяется подключение. */ Confirming, /**< Ожидается подтверждение нового IP. */ Connected, /**< Настройки подтверждены. */ ConnectionFailed, /**< Не удалось подключиться. */ SaveFailed /**< Ошибка записи в NVS. */ };

uint32_t apStarted; /**< Начало сеанса точки, мс, сохраняется при смене имени. */
uint32_t apActivity; /**< Последнее действие пользователя точки, мс. */
uint32_t offlineAt; /**< Начало текущего цикла восстановления Wi-Fi, мс. */
uint32_t reconnects; /**< Число восстановлений связи после первого подключения. */
uint32_t scanAt; /**< Момент последнего запуска поиска Wi-Fi, мс. */
bool wasOnline; /**< На предыдущей итерации станция имела адрес. */
bool everOnline; /**< Было хотя бы одно соединение с роутером. */
Reliability::Retry retryStage = Reliability::Retry::Wait; /**< Последняя выполненная ступень восстановления. */
uint32_t trialId; /**< Идентификатор текущего пробного подключения. */
uint32_t boots; /**< Число запусков с начала диагностического учёта. */
uint32_t crashes; /**< Число сбросов из-за аварии, питания или watchdog. */
bool badSettings; /**< При чтении NVS отклонён хотя бы один параметр. */
uint8_t failedReadings; /**< Последовательные ошибки DS18B20 с насыщением на трёх. */
uint32_t sensorErrors; /**< Число неудачных опросов с запуска. */
OneButton boot; /**< Обработчик короткого нажатия и удержания BOOT. */
ConcurrentWebServer web(80); /**< HTTP-сервер веб-интерфейса на три активных соединения. */
NetworkSpeedTest networkSpeedTest; /**< Отдельная задача отправки тестовых данных. */
Preferences preferences; /**< Хранилище настроек в пространстве sensor раздела NVS. */
NetworkSettings saved{}; /**< Подтверждённые параметры для подключения и отката. */
NetworkSettings candidate{}; /**< Параметры на время пробного подключения. */
char accessPointName[33] = "SENSOR-SETUP"; /**< SSID открытой точки настройки, до 32 байт. */
char formToken[33]; /**< Токен текущего запуска для проверки отправленных форм. */
SetupState setupState = SetupState::Idle; /**< Текущий этап настройки подключения к роутеру. */
bool storageReady; /**< Удалось открыть хранилище настроек. */
bool setupActive; /**< Открытая точка настройки работает. */
bool webStarted; /**< HTTP-сервер уже запущен. */
uint32_t setupChangedAt; /**< Метка начала текущего этапа настройки, мс. */
bool connectionQueued; /**< Ожидается запуск пробного подключения после ответа браузеру. */
bool apRestartQueued; /**< Требуется перезапуск точки после смены SSID. */
uint32_t apSavedAt; /**< Время сохранения имени точки, мс от старта. */
bool apFailed; /**< Последняя попытка открыть точку завершилась ошибкой. */
float sensorTemperature = NAN; /**< Усреднённая температура, °C, либо NAN при отсутствии данных. */
bool sensorChecked = false; /**< Получен первый результат опроса, включая ошибку. */
TemperatureAverage temperatureAverage; /**< Буфер последних измерений DS18B20 для усреднения. */
uint8_t averagingSamples = 1; /**< Число отсчётов в среднем, от 1 до 10. */
TemperatureHistory temperatureHistory; /**< Общая история измерений для LCD и браузера. */
uint32_t lastHistoryAtMs; /**< Время добавления последней точки графика, мс от запуска. */
uint8_t screenTimeoutMinutes = Screen::defaultTimeoutMinutes; /**< Задержка выключения подсветки, мин. Ноль отключает таймер. */
bool sendLightEnabled = true; /**< Разрешает вспышки RGB при результате отправки. */
uint32_t screenUpdatedAt; /**< Метка последнего обновления содержимого LCD, мс. */
ControllerProtocol::Config controller = ControllerProtocol::defaults(); /**< Действующие настройки передачи температуры на контроллер. */

/**
 * @brief Проверяет состояние станции Wi-Fi.
 * @return true при соединении с роутером.
 */
bool connected() {
  return WiFi.status() == WL_CONNECTED;
}

/**
 * @brief Определяет интерфейс, на который пришёл HTTP-запрос.
 * @return true для запроса через точку настройки.
 */
bool fromSetupNetwork() {
  return setupActive && web.client().localIP() == WiFi.softAPIP();
}

/**
 * @brief Экранирует специальные символы для вставки в HTML.
 * @param value Текст или значение атрибута.
 * @return Строка с HTML-сущностями.
 */
String escaped(const String& value) {
  String result;
  result.reserve(value.length());
  for (char ch : value) {
    switch (ch) {
      case '&': result += "&amp;"; break;
      case '<': result += "&lt;"; break;
      case '>': result += "&gt;"; break;
      case '"': result += "&quot;"; break;
      case '\'': result += "&#39;"; break;
      default: result += ch; break;
    }
  }
  return result;
}

/**
 * @brief Добавляет навигацию и отправляет страницу клиенту.
 * @param content Содержимое основной секции HTML.
 * @param code Код ответа HTTP.
 */
void sendPage(const String& content, int code = 200) {
  if (fromSetupNetwork()) apActivity = millis();
  String page;
  if (!page.reserve(strlen(pageStart) + content.length() + 640)) {
    web.send(503, "text/plain", "Busy");
    return;
  }
  page += pageStart;
  const String uri = web.uri();
  const bool settings = uri == "/settings";
  page += F("<a href=\"/\"");
  if (uri == "/") page += F(" aria-current=\"page\"");
  page += F(">Состояние</a><a href=\"/settings\"");
  if (settings) page += F(" aria-current=\"page\"");
  page += F(">Настройки</a><a href=\"/network\"");
  if (uri == "/network" || uri == "/wifi" || uri == "/network/ap") page += F(" aria-current=\"page\"");
  page += F(">Сеть</a>");
  page += F("</nav>");
  page += connected() ? F("<div class='online'>В сети</div>") : F("<div class='online offline'>Нет сети</div>");
  page += F("</header><section>");
  page += content;
  page += pageEnd;
  web.sendHeader("Cache-Control", "no-store");
  web.send(code, "text/html; charset=utf-8", page);
}

/**
 * @brief Выбирает сообщение о сбое подключения или сохранения параметров.
 * @return Сообщение из флеш-памяти либо nullptr при отсутствии ошибки.
 */
const __FlashStringHelper* networkError() {
  if (setupState == SetupState::ConnectionFailed) return F("Изменения сети отменены. Восстановлены предыдущие параметры.");
  if (setupState == SetupState::SaveFailed || !storageReady) return F("Ошибка сохранения настроек сети.");
  if (apFailed) return F("Не удалось запустить точку доступа.");
  if (saved.credentials.ssid[0] && !connected() && setupState != SetupState::Connecting) {
    return F("Нет подключения к сохранённой сети Wi-Fi.");
  }
  return nullptr;
}

/**
 * @brief Переводит показания монотонного таймера ESP32 в секунды.
 * @return Время работы с запуска, с.
 */
uint32_t uptimeSeconds() {
  return esp_timer_get_time() / 1000000ULL;
}

/** @brief Добавляет достоверную точку по истечении интервала истории. */
void recordTemperatureHistory() {
  const uint32_t now = millis();
  // Беззнаковая разность сохраняет интервал при переполнении millis().
  if (temperatureHistory.size() &&
      now - lastHistoryAtMs < TemperatureHistory::intervalSeconds * 1000UL) return;
  if (failedReadings || !isfinite(sensorTemperature)) return;
  temperatureHistory.push({uptimeSeconds(), sensorTemperature});
  lastHistoryAtMs = now;
}

/**
 * @brief Определяет местное время для выбора фона и подписей оси.
 * @return Минуты от полуночи либо −1 до первой синхронизации.
 */
int localMinute() {
  if (!NetworkTime::synced()) return -1;
  time_t now = time(nullptr);
  struct tm local{};
  localtime_r(&now, &local);
  return local.tm_hour * 60 + local.tm_min;
}

/**
 * @brief Выбирает пейзаж по времени и температуре с приоритетом ночного режима.
 * @return Индекс сцены от 0 до 3 в порядке день, холод, тепло, ночь.
 */
int natureScene() {
  const int minute = localMinute();
  if (minute >= 0 && (minute < 360 || minute >= 1320)) return 3;
  if (sensorTemperature <= 0) return 1;
  if (sensorTemperature >= 28 || minute >= 1080) return 2;
  return 0;
}

/**
 * @brief Сравнивает текущую температуру с отсчётом возрастом от 60 до 61 минуты.
 * @param now Время работы, с.
 * @return Изменение в °C с точностью до десятых или пустая строка без пары измерений.
 */
String hourlyChange(uint32_t now) {
  if (!isfinite(sensorTemperature)) return "";
  for(size_t i=temperatureHistory.size(); i>0; --i) {
    const auto& point=temperatureHistory.at(i-1);
    const uint32_t age=now-point.time;
    if (age<3600) continue;
    if (age>3660) break;
    const int delta=lroundf((sensorTemperature-point.celsius)*10);
    String change=String(delta/10.0f,1);
    change.replace('.',',');
    if(delta>0) change="+"+change;
    return change;
  }
  return "";
}

/** @brief Передаёт браузеру временную шкалу и точки температуры в JSON. */
void temperatureHistoryJson() {
  const uint32_t now = uptimeSeconds();
  String json;
  json.reserve(2400);
  json += F("{\"now\":");
  json += String(now);
  json += F(",\"minute\":");
  json += String(localMinute());
  json += F(",\"windowSeconds\":");
  json += String(TemperatureHistory::windowSeconds);
  json += F(",\"intervalSeconds\":");
  json += String(TemperatureHistory::intervalSeconds);
  json += F(",\"points\":[");
  bool needsComma = false;
  for (size_t i = 0; i < temperatureHistory.size(); ++i) {
    const auto& point = temperatureHistory.at(i);
    if (now - point.time > TemperatureHistory::windowSeconds) continue;
    if (needsComma) json += ',';
    json += '[';
    json += String(point.time);
    json += ',';
    json += String(point.celsius, 1);
    json += ']';
    needsComma = true;
  }
  json += F("]}");
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

/**
 * @brief Проверяет наличие незавершённой смены сети.
 * @return true при временной конфигурации.
 */
bool trialActive();

/** Общие поля первого HTML-ответа и последующих обновлений JSON. */
struct Dashboard {
  String temperature; /**< Показание с десятичной запятой или прочерк. */
  String trend; /**< Изменение за час либо пояснение. */
  String wifi; /**< Имя сети активного интерфейса. */
  String address; /**< Адрес с уровнем сигнала станции. */
  String controllerState; /**< Состояние отправки и чтения. */
  String response; /**< Давность ответа контроллера. */
  String uptime; /**< Время работы с запуска. */
  String summary; /**< Общая оценка состояния. */
  String alerts[5]; /**< Диагностика контроллера, сети, датчика, NVS и NTP. */
  int scene; /**< Индекс пейзажа Nature. */
  bool online; /**< Есть связь с роутером. */
};

/**
 * @brief Собирает состояние, не раскрывая пароли и токены форм.
 * @param d Данные для браузера.
 */
void dashboard(Dashboard& d) {
  const bool ap = fromSetupNetwork();
  d.online = connected();
  d.scene = natureScene();
  const uint32_t now = uptimeSeconds();
  char clock[16]; /**< Часы, минуты и секунды в пределах суток. */
  snprintf(clock,sizeof(clock),"%02u:%02u:%02u",unsigned(now/3600%24),unsigned(now/60%60),unsigned(now%60));
  if (now >= 86400) d.uptime = String(now/86400)+" д ";
  d.uptime += clock;
  d.temperature = isfinite(sensorTemperature) ? String(sensorTemperature,1) : String("—");
  d.temperature.replace('.',',');
  d.trend = hourlyChange(now);
  if (d.trend.length()) d.trend += " °C за час";
  else d.trend = isfinite(sensorTemperature) ? "Последнее измерение" : "Нет показаний";
  d.wifi = ap ? WiFi.softAPSSID() : d.online ? WiFi.SSID() : String("Нет сети");
  if (d.online && !ap) d.address = String(WiFi.RSSI())+" дБм · ";
  d.address += ap ? WiFi.softAPIP().toString() : d.online ? WiFi.localIP().toString() : String("—");
  const auto& t = ControllerProtocol::stats();
  const uint32_t age = now-t.lastSentSeconds;
  const bool linked = d.online && t.sent && !t.error[0] && age <= uint32_t(controller.intervalSeconds)*2+5;
  d.controllerState = !controller.enabled ? "Выключен" : linked ? "На связи" :
      (!t.sent && !t.failures && !t.error[0]) ? "Ожидание" : "Нет связи";
  if (!controller.enabled) d.response = "Передача отключена";
  else if (t.sent) d.response = String("Последний ответ ")+String(age)+" с назад";
  else d.response = "Нет успешного обмена";
  if (controller.enabled && t.error[0]) d.alerts[0] = String("Контроллер · ")+t.error;
  if (const auto* error=networkError()) d.alerts[1] = error;
  if (trialActive()) d.alerts[1] = "Временное подключение. Подтвердите новый адрес на вкладке «Сеть».";
  if (!sensorChecked) d.trend = "Первое измерение";
  else if (failedReadings >= 3) d.alerts[2] = "DS18B20: три ошибки подряд. Проверьте подключение.";
  else if (failedReadings == 2) d.alerts[2] = "DS18B20: ошибка измерения, повторяем опрос.";
  else if (failedReadings) d.trend = "Повторяем измерение";
  if (badSettings) d.alerts[3] = "Ошибка настроек NVS. Проверьте сохранённые параметры.";
  if (NetworkTime::stale()) d.alerts[4] = "Нет синхронизации NTP более суток.";
  bool warning = failedReadings || (controller.enabled && !linked);
  for (const String& alert : d.alerts) warning |= !alert.isEmpty();
  d.summary = warning ? "Проверьте состояние" : "Ошибок нет";
}

/**
 * @brief Экранирует строку JSON, включая управляющие символы в SSID.
 * @param out Накапливаемый ответ.
 * @param value Текст поля.
 */
void jsonText(String& out,const String& value) {
  out += '"';
  for (unsigned char c : value) {
    if (c < 32) {
      char code[7]; /**< Управляющий символ в форме Unicode escape. */
      snprintf(code,sizeof(code),"\\u%04x",unsigned(c));
      out += code;
    } else {
      if (c=='"' || c=='\\') out += '\\';
      out += char(c);
    }
  }
  out += '"';
}

/** @brief Отправляет только изменяемые значения карточек без шаблонов и графики. */
void statusJson() {
  Dashboard d;
  dashboard(d);
  String out;
  if (!out.reserve(1536)) {
    web.send(503,"text/plain","Busy");
    return;
  }
  out = d.online ? "{\"online\":true" : "{\"online\":false";
  out += ",\"scene\":";
  out += String(d.scene);
  out += ",\"temperature\":"; jsonText(out,d.temperature);
  out += ",\"trend\":"; jsonText(out,d.trend);
  out += ",\"wifi\":"; jsonText(out,d.wifi);
  out += ",\"address\":"; jsonText(out,d.address);
  out += ",\"controller\":"; jsonText(out,d.controllerState);
  out += ",\"response\":"; jsonText(out,d.response);
  out += ",\"uptime\":"; jsonText(out,d.uptime);
  out += ",\"summary\":"; jsonText(out,d.summary);
  out += ",\"alerts\":[";
  bool comma = false;
  for (const String& alert : d.alerts) if (alert.length()) {
    if (comma) out += ',';
    jsonText(out,alert);
    comma = true;
  }
  out += "]}";
  web.sendHeader("Cache-Control","no-store");
  web.send(200,"application/json; charset=utf-8",out);
}

/** @brief Формирует первую страницу состояния с текущими значениями. */
void statusPage() {
  if (trialActive()) { web.sendHeader("Location","/network"); web.send(303); return; }
  Dashboard d;
  dashboard(d);
  String body;
  body.reserve(15000);
  body += F("<div id='status-details' class='dashboard'><div class='hero scene");
  body += String(d.scene);
  body += F("'>");
  body += landscape;
  body += F("<div class='label'>DS18B20</div><div class='reading'>");
  body += d.temperature;
  body += F("<sup>°C</sup></div><div class='trend'>");
  body += escaped(d.trend);
  body += F("</div></div><article class='tile item wifi'><div><small>Wi-Fi</small><b>");
  body += escaped(d.wifi);
  body += F("</b><small>");
  body += escaped(d.address);
  body += F("</small></div></article><article class='tile item controller'><div><small>Контроллер</small><b>");
  body += d.controllerState;
  body += F("</b><small>");
  body += d.response;
  body += F("</small></div></article><article class='tile item uptime'><div><small>Время работы</small><b>");
  body += d.uptime;
  body += F("</b><small>");
  body += d.summary;
  body += F("</small></div></article>");
  for (const String& alert : d.alerts) if (alert.length())
    body += String("<p class='full-tile' role='alert'>")+escaped(alert)+"</p>";
  body += F("</div>");
  body += temperatureChart;
  body += statusRefresh;
  sendPage(body);
}

/** @brief Перенаправляет браузер на страницу настройки сети. */
void redirectToNetwork() {
  web.sendHeader("Location", "/network");
  web.sendHeader("Cache-Control", "no-store");
  web.send(303, "text/plain", "");
}

/**
 * @brief Сверяет токен формы и при несовпадении отправляет HTTP 403.
 * @return true, если запрос разрешено обрабатывать дальше.
 */
bool validFormToken() {
  if (web.arg("token") == formToken) {
    if (fromSetupNetwork()) apActivity = millis();
    return true;
  }
  sendPage(F("<h1>Сеть</h1><p>Откройте <a href=\"/network\">форму настройки</a> заново.</p>"), 403);
  return false;
}

/**
 * @brief Проверяет, занята ли станция пробным подключением.
 * @return true до подтверждения или отмены.
 */
bool trialActive() {
  return setupState == SetupState::Connecting || setupState == SetupState::Confirming;
}

/**
 * @brief Вычисляет время до обязательного возврата к сохранённой сети.
 * @return Остаток в секундах с округлением вверх.
 */
uint32_t trialSeconds() {
  return (Reliability::remaining(millis() - setupChangedAt, Reliability::confirmLimit) + 999) / 1000;
}

/** @brief Выводит сетевые формы и результат проверки подключения. */
void openForm() {
  String body;
  if (setupState == SetupState::Confirming) {
    const String ip = WiFi.localIP().toString();
    body = F("<article class='tile'><h2>Подтверждение сети</h2><p>Подключение временное. До отмены осталось <b id='ttl'>");
    body += String(trialSeconds());
    body += F("</b> с.</p>");
    if (fromSetupNetwork()) {
      body += F("<p>Переключитесь на домашнюю сеть и откройте <a href='http://");
      body += ip + "/network'>" + ip + "/network</a> для подтверждения.</p>";
    }
    body += F("<form method='post' action='/wifi/confirm'><input type='hidden' name='token' value='");
    body += formToken;
    body += F("'><input type='hidden' name='trial' value='");
    body += String(trialId) + "'>";
    if (!fromSetupNetwork()) body += F("<button name='accept' value='1'>Подтвердить новый адрес</button>");
    body += F("<button class='secondary' name='accept' value='0'>Вернуть прежнюю сеть</button></form></article>"
              "<script>const ttl=document.querySelector('#ttl');setInterval(()=>{if(+ttl.textContent>0)ttl.textContent--;else location.reload()},1000)</script>");
    sendPage(body);
    return;
  }
  if (setupState == SetupState::Connecting) {
    body += F("<p>Датчик переподключается. Откройте /network по IP с экрана в домашней сети и подтвердите подключение в течение 120 секунд.</p><script>setTimeout(()=>location.reload(),2500)</script>");
    sendPage(body);
    return;
  }
  if (setupState == SetupState::Connected && connected()) {
    const String ip = WiFi.localIP().toString();
    body += F("<p>Подключение сохранено. Адрес датчика в домашней сети: <a href=\"http://");
    body += ip;
    body += F("/\">");
    body += ip;
    body += F("</a>.</p>");
  }
  if (const auto* error = networkError()) {
    body += F("<p role=\"alert\">");
    body += error;
    body += F("</p>");
  }
  String form = wifiForm;
  form.replace("%FORM_TOKEN%", formToken);
  form.replace("%KEEP_PASSWORD%", saved.credentials.password[0] ?
      "<div class=\"address-modes\"><label><input type=\"checkbox\" name=\"keep_password\" value=\"1\" checked> Сохранить прежний пароль, если поле пустое</label></div>" : "");
  form.replace("%DHCP%", saved.address ? "" : "checked");
  form.replace("%STATIC%", saved.address ? "checked" : "");
  form.replace("%ADDRESS%", saved.address ? IPAddress(saved.address).toString() : String());
  form.replace("%MASK%", saved.mask ? IPAddress(saved.mask).toString() : String());
  form.replace("%GATEWAY%", saved.gateway ? IPAddress(saved.gateway).toString() : String());
  form.replace("%DNS%", saved.dns ? IPAddress(saved.dns).toString() : String());
  form.replace("%STA_SSID%", escaped(saved.credentials.ssid));
  body += F("<div class=\"tile-grid net\">");
  body += form;
  form = apForm;
  form.replace("%FORM_TOKEN%", formToken);
  form.replace("%AP_SSID%", escaped(accessPointName));
  body += form;
  body += F("<article class=\"tile current\"><h2>Текущее подключение</h2><dl><div><dt>Сеть</dt><dd>");
  body += connected() ? escaped(WiFi.SSID()) : String("Нет подключения");
  body += F("</dd></div><div><dt>IP-адрес</dt><dd>");
  body += connected() ? WiFi.localIP().toString() : String("—");
  body += F("</dd></div><div><dt>Сигнал</dt><dd>");
  body += connected() ? String(WiFi.RSSI()) + " дБм" : String("—");
  body += F("</dd></div></dl>");
  body += networkSpeedTestControls;
  body += F("</article></div>");
  sendPage(body);
}

/**
 * @brief Расшифровывает последнюю причину запуска ESP32.
 * @return Краткая подпись для диагностики.
 */
const char* resetLabel() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "Подача питания";
    case ESP_RST_SW: return "Программный сброс";
    case ESP_RST_EXT: return "Внешний сброс";
    case ESP_RST_PANIC: return "Авария программы";
    case ESP_RST_BROWNOUT: return "Просадка питания";
    case ESP_RST_WDT:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT: return "Сторожевой таймер";
    case ESP_RST_DEEPSLEEP: return "Пробуждение";
    default: return "Другая причина";
  }
}

/** @brief Обнуляет статистику контроллера по явному запросу из настроек. */
void resetStats() {
  if (!validFormToken()) return;
  ControllerProtocol::clearStats();
  web.sendHeader("Location", "/settings");
  web.send(303);
}

/** @brief Подставляет настройки и статистику передачи в шаблон страницы. */
void settingsPage() {
  String form = deviceForm;
  form.replace("%FORM_TOKEN%", formToken);
  String options;
  for (uint8_t minutes : Screen::timeoutOptions) {
    options += F("<option value=\"");
    options += String(minutes);
    options += '"';
    if (minutes == screenTimeoutMinutes) options += F(" selected");
    options += '>';
    if (!minutes) options += F("Не выключать");
    else {
      options += String(minutes);
      options += minutes == 1 ? F(" минута") : minutes == 3 ? F(" минуты") : F(" минут");
    }
    options += F("</option>");
  }
  form.replace("%SCREEN_OPTIONS%", options);
  form.replace("%SEND_LIGHT_CHECKED%", sendLightEnabled ? "checked" : "");
  options = "";
  for (uint8_t samples = 1; samples <= TemperatureAverage::maxSamples; ++samples) {
    options += F("<option value=\"");
    options += String(samples);
    options += '"';
    if (samples == averagingSamples) options += F(" selected");
    options += '>';
    options += String(samples);
    options += F("</option>");
  }
  form.replace("%AVERAGE_OPTIONS%", options);
  form.replace("%CTRL_TOKEN%", formToken);
  form.replace("%HAS_SECRET%", controller.password[0] ? "1" : "0");
  form.replace("%CTRL_ENABLED%", controller.enabled ? "checked" : "");
  form.replace("%CTRL_HOST%", escaped(controller.host));
  form.replace("%CTRL_PORT%", String(controller.port));
  form.replace("%CTRL_ID%", String(controller.sensorId));
  form.replace("%CTRL_INTERVAL%", String(controller.intervalSeconds));
  form.replace("%CTRL_LOGIN%", escaped(controller.login));
  const auto& stats = ControllerProtocol::stats();
  String statistics = F("<article class=\"tile\"><h2>Статистика передачи</h2><div class=\"stats-summary\"><div><small>Отправлено</small><b>");
  statistics += String(stats.sent);
  statistics += F("</b></div><div><small>Ошибки</small><b>");
  statistics += String(stats.failures);
  statistics += F("</b></div><div><small>Попытки</small><b>");
  statistics += String(stats.attempts);
  statistics += F("</b></div></div><dl>");
  /**
   * @brief Добавляет строку статистики с экранированным значением.
   * @param label Подпись показателя.
   * @param value Выводимое значение.
   */
  auto row = [&statistics](const char* label, const String& value) {
    statistics += F("<div><dt>");
    statistics += label;
    statistics += F("</dt><dd>");
    statistics += escaped(value);
    statistics += F("</dd></div>");
  };
  row("Ошибки отправки", String(stats.failures));
  row("Последняя отправка", stats.sent ? String(uptimeSeconds()-stats.lastSentSeconds)+" с назад" : String("—"));
  row("Последний HTTP отправки", stats.lastHttp ? String(stats.lastHttp) : String("—"));
  statistics += F("</dl><details><summary>Подробная статистика</summary><dl>");
  const auto& total = ControllerProtocol::totals();
  row("Всего попыток", String(total.attempts));
  row("Всего отправлено", String(total.sent));
  row("Всего ошибок передачи", String(total.failures));
  if (stats.attempts) row("Последняя попытка", String(uptimeSeconds()-stats.lastTry)+" с назад");
  if (stats.failures) row("Последняя ошибка", String(uptimeSeconds()-stats.lastErrorAt)+" с назад");
  row("Ошибка отправки", stats.error[0] ? String(stats.error) : String("—"));
  statistics += F("</dl><p>Основные счётчики относятся к текущей конфигурации. Общие — с запуска или сброса.</p>"
                  "<form method='post' action='/settings/reset-stats'><input type='hidden' name='token' value='");
  statistics += formToken;
  statistics += F("'><button type='submit' class='secondary'>Сбросить статистику</button></form>"
                  "<p><a href='/settings'>Обновить статистику</a></p><h2>Диагностика</h2><dl>");
  row("Последний запуск", resetLabel());
  row("Запуски с v11", String(boots));
  row("Аварийные сбросы", String(crashes));
  row("Свободно RAM", String(ESP.getFreeHeap())+" Б");
  row("Минимум RAM", String(ESP.getMinFreeHeap())+" Б");
  row("Крупнейший блок RAM", String(ESP.getMaxAllocHeap())+" Б");
  row("Свободно PSRAM", String(ESP.getFreePsram())+" Б");
  row("Восстановления Wi-Fi", String(reconnects));
  row("Ошибки датчика", String(sensorErrors));
  row("Циклы NTP", String(NetworkTime::attempts));
  row("Синхронизации", String(NetworkTime::successes.load()));
  row("Тайм-ауты NTP", String(NetworkTime::timeouts));
  if (NetworkTime::attempts) row("Начало цикла NTP", String(uptimeSeconds()-NetworkTime::attemptedAt)+" с назад");
  if (NetworkTime::synced()) {
    const uint32_t age = uptimeSeconds() - NetworkTime::lastSync.load();
    row("Последняя синхронизация", String(age)+" с назад");
    if (NetworkTime::running && !NetworkTime::pending() && age < NetworkTime::intervalMs/1000)
      row("Плановая синхронизация", "через "+String((NetworkTime::intervalMs/1000-age+59)/60)+" мин");
  }
  statistics += F("</dl></details></article>");
  form += statistics;
  String ntp = ntpForm;
  ntp.replace("%FORM_TOKEN%", formToken);
  ntp.replace("%NTP_ENABLED%", NetworkTime::config.enabled ? "checked" : "");
  ntp.replace("%NTP_HOST%", escaped(NetworkTime::config.host));
  ntp.replace("%NTP_HOURS%", String(int(NetworkTime::config.hours)));
  ntp.replace("%NTP_STATUS%", NetworkTime::status());
  ntp.replace("%NTP_DISABLED%", NetworkTime::running ? "" : "disabled");
  form += ntp;
  sendPage(form);
}

/**
 * @brief Разбирает до пяти десятичных цифр и проверяет границы.
 * @param field Имя поля HTTP-формы.
 * @param minimum Нижняя допустимая граница.
 * @param maximum Верхняя допустимая граница.
 * @param output Значение при успешной проверке.
 * @return true для числа в указанном диапазоне.
 */
bool readNumber(const char* field, unsigned long minimum, unsigned long maximum, uint16_t& output) {
  const String value = web.arg(field);
  if (value.isEmpty() || value.length() > 5 || strspn(value.c_str(), "0123456789") != value.length()) return false;
  const unsigned long number = value.toInt();
  if (number < minimum || number > maximum) return false;
  output = number;
  return true;
}

/** @brief Возвращает состояние NTP с кодом 202 во время ожидания ответа. */
void ntpStatus() {
  web.sendHeader("Cache-Control", "no-store");
  const bool pending = NetworkTime::pending();
  web.send(pending ? 202 : 200, "text/plain; charset=utf-8", NetworkTime::status());
}

/** @brief По запросу браузера перезапускает SNTP и сообщает состояние синхронизации. */
void refreshNtp() {
  if (!validFormToken()) return;
  if (!NetworkTime::config.enabled || !connected()) {
    web.send(409, "text/plain; charset=utf-8", "Включите NTP и подключитесь к Wi-Fi.");
    return;
  }
  NetworkTime::stop();
  NetworkTime::tick(true);
  ntpStatus();
}

/** @brief Проверяет и сохраняет сервер, смещение UTC и разрешение NTP. */
void submitNtp() {
  if (!validFormToken()) return;
  NetworkTime::Config next;
  String host = web.arg("ntp_host");
  host.trim();
  const String zone = web.arg("ntp_hours");
  char* end = nullptr;
  const long hours = strtol(zone.c_str(), &end, 10);
  if (!NetworkTime::validHost(host) || zone.isEmpty() || zone.length() > 3 ||
      end != zone.c_str() + zone.length() || hours < -12 || hours > 14) {
    sendPage(F("<h1>Проверьте адрес NTP и смещение UTC от −12 до +14 часов</h1><a href='/settings'>Вернуться</a>"), 400);
    return;
  }
  next.enabled = web.arg("ntp_enabled") == "1";
  next.hours = hours;
  host.toCharArray(next.host, sizeof(next.host));
  if (!storageReady || preferences.putBytes("ntp", &next, sizeof(next)) != sizeof(next)) {
    sendPage(F("<h1>Ошибка сохранения NTP</h1><a href='/settings'>Вернуться</a>"), 500);
    return;
  }
  NetworkTime::stop();
  NetworkTime::config = next;
  // Смещение применяется и при выключенной синхронизации.
  String tz = "UTC" + String(-int(next.hours));
  setenv("TZ", tz.c_str(), 1);
  tzset();
  NetworkTime::tick(connected() && !trialActive());
  web.sendHeader("Location", "/settings#ntp");
  web.send(303);
}

/** @brief Проверяет параметры контроллера и применяет их после записи в NVS. */
void submitController() {
  if (!validFormToken()) return;
  ControllerProtocol::Config next = controller;
  const String host = web.arg("host");
  const String login = web.arg("login");
  const String password = web.arg("password");
  next.enabled = web.arg("enabled") == "1";
  if ((host.length() && !NetworkTime::validHost(host)) || host.length() >= sizeof(next.host) || (next.enabled && host.isEmpty()) ||
      strspn(host.c_str(), "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != host.length() ||
      login.length() >= sizeof(next.login) || password.length() >= sizeof(next.password) ||
      login.indexOf(':') >= 0 || strlen(login.c_str()) != login.length() ||
      strlen(password.c_str()) != password.length() ||
      !readNumber("port", 1, 65535, next.port) ||
      !readNumber("sensor_id", 1, 65535, next.sensorId) ||
      !readNumber("interval", 5, 3600, next.intervalSeconds)) {
    sendPage(F("<h1>Проверьте параметры контроллера</h1><p>Укажите адрес, порт 1–65535, номер датчика и интервал 5–3600 секунд. <a href=\"/settings\">Вернуться</a></p>"), 400);
    return;
  }
  host.toCharArray(next.host, sizeof(next.host));
  login.toCharArray(next.login, sizeof(next.login));
  const bool recipientChanged = host != controller.host || next.port != controller.port || login != controller.login;
  if (recipientChanged && controller.password[0] && !password.length() && web.arg("clear_password") != "1") {
    sendPage(F("<h1>Изменён получатель</h1><p>Введите пароль заново или отметьте удаление сохранённого пароля. "
               "<a href='/settings'>Вернуться</a></p>"), 400);
    return;
  }
  if (recipientChanged || password.length() || web.arg("clear_password") == "1")
    memset(next.password, 0, sizeof(next.password));
  // Пустой ввод сохраняет пароль только для того же получателя.
  if (web.arg("clear_password") == "1") next.password[0] = 0;
  else if (password.length()) password.toCharArray(next.password, sizeof(next.password));
  if (!storageReady || preferences.putBytes("controller", &next, sizeof(next)) != sizeof(next)) {
    sendPage(F("<h1>Ошибка сохранения</h1><p><a href=\"/settings\">Вернуться</a></p>"), 500);
    return;
  }
  if (recipientChanged || next.enabled != controller.enabled || next.sensorId != controller.sensorId ||
      next.intervalSeconds != controller.intervalSeconds || strcmp(next.password, controller.password))
    ControllerProtocol::newSession();
  controller = next;
  web.sendHeader("Location", "/settings");
  web.send(303, "text/plain", "");
}

/** @brief Сохраняет размер окна усреднения и обновляет показание датчика. */
void submitTemperatureSettings() {
  if (!validFormToken()) return;
  const String input = web.arg("average_samples");
  const long samples = input.toInt();
  if (input.isEmpty() || input.length() > 2 || strspn(input.c_str(), "0123456789") != input.length() ||
      samples < 1 || samples > TemperatureAverage::maxSamples) {
    sendPage(F("<h1>Проверьте усреднение</h1><p>Выберите от 1 до 10 измерений. <a href=\"/settings\">Вернуться</a></p>"), 400);
    return;
  }
  if (!storageReady || preferences.putUChar("avg-samples", samples) != sizeof(uint8_t)) {
    sendPage(F("<h1>Ошибка сохранения</h1><p><a href=\"/settings\">Вернуться к настройкам</a></p>"), 500);
    return;
  }
  averagingSamples = samples;
  sensorTemperature = failedReadings ? NAN : temperatureAverage.value(averagingSamples);
  web.sendHeader("Location", "/settings");
  web.sendHeader("Cache-Control", "no-store");
  web.send(303, "text/plain", "");
}

/** @brief Сохраняет разрешение световой индикации передачи. */
void submitSendLight() {
  if (!validFormToken()) return;
  const bool enabled = web.arg("send_light") == "1";
  if (!storageReady || preferences.putUChar("send-light", enabled ? 1 : 0) != sizeof(uint8_t)) {
    sendPage(F("<h1>Ошибка сохранения</h1><p><a href='/settings'>Вернуться к настройкам</a></p>"), 500);
    return;
  }
  sendLightEnabled = enabled;
  StatusLight::tick(sendLightEnabled);
  web.sendHeader("Location", "/settings");
  web.sendHeader("Cache-Control", "no-store");
  web.send(303, "text/plain", "");
}

/** @brief Сохраняет тайм-аут LCD и индикацию передачи, затем пробуждает экран. */
void submitSettings() {
  if (!validFormToken()) return;
  const String input = web.arg("screen_timeout");
  const long minutes = input.toInt();
  if (input.isEmpty() || input.length() > 2 || strspn(input.c_str(), "0123456789") != input.length() ||
      !Screen::validTimeout(minutes)) {
    sendPage(F("<h1>Проверьте время отключения подсветки</h1><p>Выберите значение из списка. <a href=\"/settings\">Вернуться к настройкам</a></p>"), 400);
    return;
  }
  if (!storageReady || preferences.putUChar("screen-minutes", minutes) != sizeof(uint8_t)) {
    sendPage(F("<h1>Ошибка сохранения</h1><p><a href=\"/settings\">Вернуться к настройкам</a></p>"), 500);
    return;
  }
  screenTimeoutMinutes = minutes;
  Screen::setTimeoutMinutes(screenTimeoutMinutes);
  if (web.arg("send_light_present") == "1") {
    const bool enabled = web.arg("send_light") == "1";
    if (preferences.putUChar("send-light", enabled ? 1 : 0) != sizeof(uint8_t)) {
      sendPage(F("<h1>Ошибка сохранения индикации</h1><p>Тайм-аут сохранён. <a href='/settings'>Вернуться к настройкам</a></p>"), 500);
      return;
    }
    sendLightEnabled = enabled;
    StatusLight::tick(sendLightEnabled);
  }
  Screen::wake();
  web.sendHeader("Location", "/settings");
  web.sendHeader("Cache-Control", "no-store");
  web.send(303, "text/plain", "");
}

/** @brief Запускает асинхронный поиск сетей Wi-Fi по запросу браузера. */
void startWifiScan() {
  if (!validFormToken()) return;
  if (trialActive()) {
    web.send(409, "text/plain", "Wi-Fi connection in progress");
    return;
  }
  scanAt = millis();
  const int16_t result = WiFi.scanNetworks(true, false, false, 150);
  web.send(result == WIFI_SCAN_FAILED ? 503 : 202, "text/plain", "");
}

/** @brief Возвращает результат сканирования без повторяющихся и пустых SSID. */
void wifiScanResults() {
  web.sendHeader("Cache-Control", "no-store");
  const int16_t count = WiFi.scanComplete();
  if (count < 0) {
    web.send(count == WIFI_SCAN_RUNNING ? 202 : 503, "text/plain", "");
    return;
  }

  constexpr uint8_t maxNetworks = 64; /**< Максимальное число вариантов в списке сетей. */
  String listed[maxNetworks]; /**< Уникальные SSID в порядке добавления в список. */
  uint8_t listedCount = 0;
  String options;
  for (int16_t i = 0; i < count && i < 256 && listedCount < maxNetworks; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    bool duplicate = false;
    for (uint8_t row = 0; row < listedCount; ++row) {
      if (ssid == listed[row]) {
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;
    listed[listedCount++] = ssid;
    const String safeName = escaped(ssid);
    options += F("<button type=\"button\" aria-pressed=\"false\" data-ssid=\"");
    options += safeName;
    options += F("\">");
    options += safeName;
    options += F("</button>");
  }
  WiFi.scanDelete();
  web.send(200, "text/html; charset=utf-8", options);
}

/**
 * @brief Отключает текущую сеть и запускает подключение с заданной адресацией.
 * @param settings Проверяемые или сохранённые параметры станции.
 * @return true, если запуск прошёл без немедленной ошибки.
 */
bool connectNetwork(const NetworkSettings& settings) {
  if (!WiFi.disconnect(false, false, 1000)) return false;
  // У STA.config порядок шлюза и маски фиксирован.
  if (!WiFi.STA.begin() ||
      !WiFi.STA.config(IPAddress(settings.address), IPAddress(settings.gateway),
                       IPAddress(settings.mask), IPAddress(settings.dns))) return false;
  return WiFi.begin(settings.credentials.ssid, settings.credentials.password) != WL_CONNECT_FAILED;
}

/** @brief Включает автоподключение и восстанавливает подтверждённую сеть. */
void restoreSavedNetwork() {
  WiFi.setAutoReconnect(true);
  if (saved.credentials.ssid[0]) {
    if (!connectNetwork(saved)) Serial.println("WIFI: saved configuration could not be applied");
  } else {
    WiFi.disconnect();
  }
}

/**
 * @brief Разбирает каноническую запись IPv4 из формы.
 * @param field Имя поля.
 * @param result Адрес при успешном разборе.
 * @return true, если обратное преобразование воспроизводит введённый адрес.
 */
bool readIPv4(const char* field, uint32_t& result) {
  String value = web.arg(field);
  value.trim();
  IPAddress ip;
  if (!ip.fromString(value) || ip.type() != IPv4 || ip.toString() != value) return false;
  result = static_cast<uint32_t>(ip);
  return true;
}

/**
 * @brief Проверяет первый октет IPv4 для настройки станции.
 * @param address Проверяемый адрес.
 * @return true для октетов 1–223, кроме 127.
 */
bool isUnicast(uint32_t address) {
  const uint8_t first = IPAddress(address)[0];
  return first > 0 && first != 127 && first < 224;
}

/**
 * @brief Проверяет маску, адреса узлов и доступность шлюза в той же подсети.
 * @param settings Статические параметры IPv4.
 * @return true при согласованных параметрах.
 */
bool validStaticAddress(const NetworkSettings& settings) {
  // После инверсии непрерывной маски единицы занимают только младшие разряды.
  const uint32_t hostMask = ~ntohl(settings.mask);
  if (!hostMask || hostMask == UINT32_MAX || (hostMask & (hostMask + 1))) return false;
  if (!isUnicast(settings.address) || !isUnicast(settings.gateway) || !isUnicast(settings.dns)) return false;
  const uint32_t network = settings.address & settings.mask;
  if ((settings.gateway & settings.mask) != network || settings.address == settings.gateway) return false;
  const uint32_t broadcast = network | ~settings.mask;
  // В подсети /31 оба адреса допустимы для узлов.
  return hostMask == 1 || (settings.address != network && settings.address != broadcast &&
                           settings.gateway != network && settings.gateway != broadcast);
}

/** @brief Проверяет форму Wi-Fi и ставит новые параметры в очередь на проверку. */
void submitWifi() {
  if (!validFormToken()) return;
  if (trialActive() || apRestartQueued) {
    redirectToNetwork();
    return;
  }
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
    sendPage(F("<h1>Ищем сети</h1><p>Дождитесь окончания поиска и <a href=\"/wifi\">вернитесь к форме</a>.</p>"), 409);
    return;
  }
  if (!storageReady) {
    setupState = SetupState::SaveFailed;
    redirectToNetwork();
    return;
  }

  const String ssid = web.arg("ssid");
  String password = web.arg("password");
  if (password.isEmpty() && web.arg("keep_password") == "1" && ssid == saved.credentials.ssid) {
    password = saved.credentials.password;
  }
  const bool hexKey = password.length() == 64 &&
      strspn(password.c_str(), "0123456789abcdefABCDEF") == 64;
  if (!web.hasArg("ssid") || ssid.isEmpty() || ssid.length() > 32 ||
      strlen(ssid.c_str()) != ssid.length() || strlen(password.c_str()) != password.length() ||
      (password.length() && !hexKey && (password.length() < 8 || password.length() > 63))) {
    sendPage(F("<h1>Проверьте данные</h1><p>Имя сети должно занимать до 32 байт. Пароль — от 8 до 63 байт или ключ из 64 шестнадцатеричных цифр. <a href=\"/wifi\">Вернуться к форме</a></p>"), 400);
    return;
  }

  NetworkSettings requested{};
  const String mode = web.arg("mode");
  if (mode != "dhcp" && mode != "static") {
    sendPage(F("<h1>Выберите способ назначения IP</h1><p><a href=\"/wifi\">Вернуться к форме</a></p>"), 400);
    return;
  }
  if (mode == "static" &&
      (!readIPv4("address", requested.address) || !readIPv4("mask", requested.mask) ||
       !readIPv4("gateway", requested.gateway) || !readIPv4("dns", requested.dns) ||
       !validStaticAddress(requested))) {
    sendPage(F("<h1>Проверьте параметры IPv4</h1><p>Укажите адрес, маску, шлюз и DNS. Адрес датчика и шлюз должны быть разными адресами в одной подсети. <a href=\"/wifi\">Вернуться к форме</a></p>"), 400);
    return;
  }
  ssid.toCharArray(requested.credentials.ssid, sizeof(requested.credentials.ssid));
  password.toCharArray(requested.credentials.password, sizeof(requested.credentials.password));
  trialId = esp_random();
  candidate = requested;
  setupState = SetupState::Connecting;
  setupChangedAt = millis();
  connectionQueued = true;
  redirectToNetwork();
  Screen::wake();
}

/** @brief Сохраняет имя открытой точки и планирует её перезапуск при необходимости. */
void submitAccessPoint() {
  if (!validFormToken()) return;
  if (trialActive() || apRestartQueued) {
    redirectToNetwork();
    return;
  }
  const String ssid = web.arg("ap_ssid");
  if (ssid.isEmpty() || ssid.length() > 32 || strlen(ssid.c_str()) != ssid.length()) {
    sendPage(F("<h1>Проверьте имя точки доступа</h1><p>Имя должно занимать до 32 байт. <a href=\"/network\">Вернуться к настройкам сети</a></p>"), 400);
    return;
  }
  if (!storageReady || preferences.putString("ap-name", ssid) != ssid.length()) {
    setupState = SetupState::SaveFailed;
    sendPage(F("<h1>Ошибка сохранения</h1><p><a href=\"/network\">Вернуться к настройкам сети</a></p>"), 500);
    return;
  }
  const bool changed = ssid != accessPointName;
  ssid.toCharArray(accessPointName, sizeof(accessPointName));
  if (setupState == SetupState::SaveFailed) setupState = SetupState::Idle;
  if (changed && setupActive) {
    apRestartQueued = true;
    apSavedAt = millis();
    sendPage(F("<h1>Имя точки сохранено</h1><p>Через несколько секунд точка перезапустится. Подключитесь к ней под новым именем и откройте <a href=\"http://192.168.4.1/network\">192.168.4.1</a>.</p>"));
  } else {
    sendPage(F("<h1>Имя точки сохранено</h1><p><a href=\"/network\">Вернуться к настройкам сети</a></p>"));
  }
}

/** @brief Отменяет пробное подключение без записи временных данных в NVS. */
void rollbackNetwork() {
  setupState = SetupState::ConnectionFailed;
  candidate = {};
  connectionQueued = false;
  restoreSavedNetwork();
  offlineAt = millis();
  retryStage = Reliability::Retry::Wait;
  Screen::wake();
}

/**
 * @brief Сверяет сеть и текущий IP, включая адрес по DHCP.
 * @return true для активного пробного соединения с назначенным адресом.
 */
bool candidateOnline() {
  return connected() && WiFi.SSID() == candidate.credentials.ssid &&
      uint32_t(WiFi.localIP()) && (!candidate.address || WiFi.localIP() == IPAddress(candidate.address));
}

/** @brief Фиксирует проверенную сеть только по запросу через новый адрес станции. */
void confirmNetwork() {
  if (!validFormToken()) return;
  if (setupState != SetupState::Confirming || !trialSeconds() ||
      web.arg("trial") != String(trialId)) {
    redirectToNetwork();
    return;
  }
  if (web.arg("accept") != "1") {
    web.send(200, "text/plain; charset=utf-8", "Возвращаем прежнюю сеть.");
    rollbackNetwork();
    return;
  }
  if (fromSetupNetwork() || !candidateOnline() || web.client().localIP() != WiFi.localIP()) {
    web.send(409, "text/plain; charset=utf-8", "Подтвердите через IP датчика в домашней сети.");
    return;
  }
  if (preferences.putBytes("wifi", &candidate, sizeof(candidate)) != sizeof(candidate)) {
    web.send(500, "text/plain; charset=utf-8", "Ошибка сохранения. Возвращаем прежнюю сеть.");
    rollbackNetwork();
    setupState = SetupState::SaveFailed;
    return;
  }
  saved = candidate;
  candidate = {};
  setupState = SetupState::Connected;
  setupChangedAt = millis();
  WiFi.setAutoReconnect(true);
  Screen::wake();
  redirectToNetwork();
}

/** @brief Отключает только интерфейс настройки, сохраняя подключение станции. */
void closeSetup() {
  apRestartQueued = false;
  if (setupActive && !WiFi.softAPdisconnect(true) && !WiFi.mode(WIFI_STA)) {
    apFailed = true;
    return;
  }
  setupActive = false;
  if (setupState == SetupState::Connected) setupState = SetupState::Idle;
  Screen::wake();
  Serial.println("SETUP: access point closed");
}

/** @brief Поднимает открытую точку, не меняя таймер текущего сеанса. */
void openSetup() {
  setupActive = WiFi.mode(WIFI_AP_STA) && WiFi.softAP(accessPointName);
  apFailed = !setupActive;
  if (apFailed) WiFi.mode(WIFI_STA);
  else Serial.println("SETUP: access point started");
}

/** @brief Долгое нажатие BOOT открывает или закрывает точку настройки. */
void startSetup() {
  Screen::wake();
  if (setupActive) {
    closeSetup();
    return;
  }
  if (!trialActive()) setupState = SetupState::Idle;
  apStarted = apActivity = millis();
  openSetup();
}

/**
 * @brief Совмещает тайм-ауты точки с задержкой закрытия после сохранения.
 * @return Время до выключения точки, мс.
 */
uint32_t apRemaining() {
  const uint32_t now = millis();
  uint32_t left = Reliability::apRemaining(now-apStarted, now-apActivity);
  if (setupState == SetupState::Connected) {
    const uint32_t grace = Reliability::remaining(now-setupChangedAt, setupCloseDelayMs);
    if (grace < left) left = grace;
  }
  return left;
}

/** @brief Обслуживает отложенную смену сети и автоматический откат. */
void updateSetup() {
  if (setupActive && !apRemaining()) closeSetup();
  if (apRestartQueued && millis() - apSavedAt >= 3000) {
    closeSetup();
    if (!setupActive) openSetup();
  }
  if (setupState == SetupState::Confirming) {
    if (!trialSeconds() || !candidateOnline()) rollbackNetwork();
    return;
  }
  if (setupState != SetupState::Connecting) return;
  if (connectionQueued) {
    // Сначала доставляем браузеру ответ, затем меняем интерфейс.
    if (millis() - setupChangedAt < 1200) return;
    connectionQueued = false;
    setupChangedAt = millis();
    WiFi.setAutoReconnect(false);
    if (!connectNetwork(candidate)) rollbackNetwork();
  } else if (candidateOnline()) {
    setupState = SetupState::Confirming;
    setupChangedAt = millis();
    Screen::wake();
  } else if (millis() - setupChangedAt >= connectTimeoutMs) rollbackNetwork();
}

/** @brief Восстанавливает Wi-Fi ступенчато, не прерывая настройку и измерения. */
void recoverWifi() {
  const uint32_t now = millis();
  if (trialActive()) return;
  if (connected()) {
    if (!wasOnline && everOnline) ++reconnects;
    wasOnline = everOnline = true;
    retryStage = Reliability::Retry::Wait;
    offlineAt = now;
    return;
  }
  if (wasOnline) offlineAt = now;
  wasOnline = false;
  if (!saved.credentials.ssid[0] || (now - scanAt < 20000 && WiFi.scanComplete() == WIFI_SCAN_RUNNING)) return;
  const auto step = Reliability::recovery(now - offlineAt, retryStage);
  if (step == Reliability::Retry::Wait) return;
  retryStage = step;
  if (step == Reliability::Retry::Connect) {
    WiFi.reconnect();
    return;
  }
  // Активный сеанс настройки не должен пропадать из-за перезапуска радио.
  if (step == Reliability::Retry::Radio) {
    offlineAt = now;
    retryStage = Reliability::Retry::Wait;
    if (!setupActive) {
      NetworkTime::stop();
      WiFi.mode(WIFI_OFF);
      WiFi.mode(WIFI_STA);
    }
  } else if (!setupActive) {
    WiFi.STA.end();
    WiFi.STA.begin();
  }
  restoreSavedNetwork();
}

/**
 * @brief Продвигает самотестирование без блокировки кнопки и сети.
 * @return true, пока стартовый экран занимает дисплей.
 */
bool showingSelfTest() {
  static bool finished=false; /**< Признак завершения стартовой последовательности. */
  static uint32_t start=millis(), completed=0, hold=0, onlineAt=0; /**< Старт теста, конец проверок, длительность показа и момент выхода в сеть, мс. */
  static int checks[5]={0}; /**< SPI, память, датчик, Wi-Fi, контроллер. Коды 0–3 означают ожидание, успех, ошибку и пропуск. */
  static int message=0; /**< Индекс сообщения в таблице стартового экрана. */
  if(setupActive || trialActive()) finished=true;
  if(finished) return false;
  const uint32_t now=millis();
  if(!hold) {
    checks[0]=Screen::spiReady()?1:2;
    if(!checks[1]) checks[1]=storageReady && !badSettings && heap_caps_check_integrity_all(false) ? 1:2;
    checks[2]=sensorChecked ? (isfinite(sensorTemperature)?1:2) : (now-start>3000?2:0);
    checks[3]=!saved.credentials.ssid[0]?3:connected()?1:(now-start>=connectTimeoutMs?2:0);
    if(checks[3]==1 && !onlineAt) onlineAt=now;
    const auto& stats=ControllerProtocol::stats();
    if(checks[2]==2 && failedReadings<3 && now-start<15000) checks[2]=0;
    if(!controller.enabled || checks[2]==2 || checks[3]>=2) checks[4]=3;
    else if(stats.sent) checks[4]=1;
    else if(stats.failures || stats.error[0] || (onlineAt && now-onlineAt>12000)) checks[4]=2;
    else checks[4]=0;
    bool ready=true;
    for(int state:checks) if(!state) ready=false;
    if(ready) {
      message=!saved.credentials.ssid[0]?6:1;
      const int errors[]={7,2,3,4,5}; /**< Код сообщения об ошибке по индексу проверки. */
      for(int i=0;i<5;++i) if(checks[i]==2){message=errors[i];break;}
      // Результат без ошибок показываем 2 с, первую ошибку оставляем на 5 с.
      hold=message==1 || message==6 ? 2000:5000;
      completed=now;
      Serial.printf("SELFTEST: spi=%d memory=%d sensor=%d wifi=%d controller=%d hold=%lu ms\n",
         checks[0],checks[1],checks[2],checks[3],checks[4],(unsigned long)hold);
    }
  }
  if(hold && now-completed>=hold) {
    finished=true;
    Screen::wake();
    return false;
  }
  Screen::selfTest(checks,message,hold?(hold-(now-completed)+999)/1000:0);
  return true;
}

/** @brief Обслуживает подсветку и выбирает экран самотеста, настройки или измерений. */
void updateScreen() {
  if (setupState != SetupState::Confirming) Screen::tick();
  if (millis() - screenUpdatedAt < 250) return;
  screenUpdatedAt = millis();
  if(showingSelfTest()) return;
  const bool online = connected();
  if (setupState == SetupState::Confirming) {
    Screen::showSetup("SAVE " + String(trialSeconds()) + " S", WiFi.localIP().toString(), "OPEN /NETWORK");
    return;
  }
  if (setupActive && (setupState != SetupState::Connected || !online)) {
    const String name = WiFi.softAPSSID();
    const bool displayable = !name.isEmpty() && name.length() <= 14 &&
        strspn(name.c_str(), "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- ") == name.length();
    Screen::showSetup("SETUP " + String((apRemaining()+999)/1000) + " S", WiFi.softAPIP().toString(), displayable ? name : String("OPEN BROWSER"));
    return;
  }
  const uint32_t now = uptimeSeconds();
  const auto& transfer = ControllerProtocol::stats();
  // Связь считается свежей в пределах двух интервалов передачи с запасом 5 с.
  const bool controllerConnected = online && controller.enabled && transfer.sent &&
      !transfer.error[0] && now - transfer.lastSentSeconds <= uint32_t(controller.intervalSeconds) * 2 + 5;
  Screen::showReadings(sensorTemperature, online ? WiFi.localIP().toString() : String(),
                       online ? WiFi.RSSI() : 0, temperatureHistory, now, controllerConnected, natureScene(), hourlyChange(now));
}

/** @brief При завершении опроса обновляет среднее и выводит результат в журнал. */
void updateTemperature() {
  float reading;
  if (!Ds18b20::tick(reading)) return;
  sensorChecked = true;
  if (isfinite(reading)) {
    failedReadings = 0;
    sensorTemperature = temperatureAverage.push(reading, averagingSamples);
  } else {
    ++sensorErrors;
    if (failedReadings < 3) ++failedReadings;
    // Пропуски не попадают в среднее. После третьего сбоя начинаем новое окно.
    if (failedReadings >= 3) temperatureAverage.push(NAN, averagingSamples);
    sensorTemperature = NAN;
  }
  if (isfinite(sensorTemperature)) {
    Serial.printf("TEMP: DS18B20 %.1f C at %lu ms\n", sensorTemperature,
                  static_cast<unsigned long>(millis()));
  } else {
    Serial.printf("TEMP: DS18B20 %s at %lu ms\n", Ds18b20::error(),
                  static_cast<unsigned long>(millis()));
  }
}

}

/**
 * @brief Проверяет строковые поля и способ адресации из записи NVS.
 * @param net Считанная сеть станции.
 * @return true, если параметры можно применить при старте.
 */
bool validSavedNetwork(const NetworkSettings& net) {
  const auto& c = net.credentials;
  if (!c.ssid[0] || !memchr(c.ssid,0,sizeof(c.ssid)) || !memchr(c.password,0,sizeof(c.password))) return false;
  const size_t n = strlen(c.password);
  if (n && (n<8 || (n==64 && strspn(c.password,"0123456789abcdefABCDEF")!=64))) return false;
  return net.address ? validStaticAddress(net) : !net.mask && !net.gateway && !net.dns;
}

/**
 * @brief Проверяет запись контроллера до чтения флага bool и строк.
 * @param cfg Загруженный блок конфигурации.
 * @return true при корректных параметрах и длинах строк.
 */
bool validSavedController(const ControllerProtocol::Config& cfg) {
  const auto* raw = reinterpret_cast<const uint8_t*>(&cfg);
  return raw[offsetof(ControllerProtocol::Config,enabled)] <= 1 &&
      memchr(cfg.host,0,sizeof(cfg.host)) && memchr(cfg.login,0,sizeof(cfg.login)) &&
      memchr(cfg.password,0,sizeof(cfg.password)) && !strchr(cfg.login,':') &&
      (cfg.host[0] ? NetworkTime::validHost(cfg.host) : !cfg.enabled) &&
      cfg.port && cfg.sensorId && cfg.intervalSeconds>=5 && cfg.intervalSeconds<=3600;
}

/** @brief Ведёт счётчики сбросов с одной записью на загрузку. */
void countStarts() {
  const uint64_t counts = preferences.getULong64("starts", 0);
  boots = uint32_t(counts) + 1;
  crashes = counts >> 32;
  const auto why = esp_reset_reason();
  if (why == ESP_RST_PANIC || why == ESP_RST_BROWNOUT || why == ESP_RST_WDT ||
      why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT) ++crashes;
  if (preferences.putULong64("starts", (uint64_t(crashes)<<32) | boots) != sizeof(counts)) badSettings = true;
}

/** @brief Настраивает периферию, загружает параметры NVS и регистрирует HTTP-маршруты. */
void setup() {
  Serial.begin(115200);
  boot.setup(bootPin, INPUT_PULLUP, true);
  boot.setPressMs(setupHoldMs);
  // Короткое нажатие будит дисплей, удержание открывает сеть настройки.
  boot.attachClick(Screen::wake);
  boot.attachLongPressStart(startSetup);
  Ds18b20::begin();

  Screen::begin();
  StatusLight::begin();
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  storageReady = preferences.begin("sensor", false);
  if (storageReady) {
    badSettings = !NetworkTime::load(preferences);
    countStarts();
    if (preferences.isKey("controller")) {
      ControllerProtocol::Config cfg{};
      if (preferences.getBytesLength("controller")==sizeof(cfg) &&
          preferences.getBytes("controller",&cfg,sizeof(cfg))==sizeof(cfg) && validSavedController(cfg))
        controller = cfg;
      else badSettings = true;
    }
    const uint8_t samples = preferences.getUChar("avg-samples", preferences.isKey("avg-samples") ? 0 : 1);
    if (samples >= 1 && samples <= TemperatureAverage::maxSamples) averagingSamples = samples;
    else badSettings = true;
    const uint8_t minutes = preferences.getUChar("screen-minutes", preferences.isKey("screen-minutes") ? 255 : Screen::defaultTimeoutMinutes);
    if (Screen::validTimeout(minutes)) screenTimeoutMinutes = minutes;
    else badSettings = true;
    const uint8_t light = preferences.getUChar("send-light", preferences.isKey("send-light") ? 255 : 1);
    if (light <= 1) sendLightEnabled = light == 1;
    else badSettings = true;
    if (preferences.isKey("wifi")) {
      NetworkSettings net{};
      const size_t n = preferences.getBytesLength("wifi");
      if ((n==sizeof(net) || n==sizeof(Credentials)) && preferences.getBytes("wifi",&net,n)==n &&
          validSavedNetwork(net)) saved = net;
      else badSettings = true;
    }
    const String storedApName = preferences.getString("ap-name", "");
    if (storedApName.length() && storedApName.length() <= 32 && strlen(storedApName.c_str()) == storedApName.length()) {
      storedApName.toCharArray(accessPointName, sizeof(accessPointName));
    } else if (preferences.isKey("ap-name")) badSettings = true;
    if (preferences.isKey("ap")) {
      // Для открытой точки переносим только SSID и удаляем запись с паролем.
      Credentials legacyAp{};
      if (storedApName.isEmpty() && preferences.getBytesLength("ap") == sizeof(legacyAp) &&
          preferences.getBytes("ap", &legacyAp, sizeof(legacyAp)) == sizeof(legacyAp) && legacyAp.ssid[0]) {
        legacyAp.ssid[sizeof(legacyAp.ssid) - 1] = '\0';
        strlcpy(accessPointName, legacyAp.ssid, sizeof(accessPointName));
        if (preferences.putString("ap-name", accessPointName) != strlen(accessPointName)) {
          Serial.println("SETUP: could not migrate access point name");
        } else {
          preferences.remove("ap");
        }
      } else {
        preferences.remove("ap");
      }
    }
  }
  Screen::setTimeoutMinutes(screenTimeoutMinutes);
  // Четыре независимых слова образуют токен формы на один запуск.
  const unsigned long tokenWords[] = {esp_random(), esp_random(), esp_random(), esp_random()};
  snprintf(formToken, sizeof(formToken), "%08lx%08lx%08lx%08lx", tokenWords[0], tokenWords[1], tokenWords[2], tokenWords[3]);
  Serial.printf("BOOT v11 reason=%d starts=%lu nvs=%d rejected=%d heap=%lu\n",
    int(esp_reset_reason()), (unsigned long)boots, storageReady, badSettings, (unsigned long)ESP.getFreeHeap());
  restoreSavedNetwork();
  offlineAt = millis();
  ControllerProtocol::begin();

  web.on("/", HTTP_GET, statusPage);
  web.on("/api/status", HTTP_GET, statusJson);
  /** @brief Отдаёт SVG-значок и разрешает браузеру кэшировать его сутки. */
  web.on("/favicon.svg", HTTP_GET, []() {
    web.sendHeader("Cache-Control", "public, max-age=86400");
    web.send(200, "image/svg+xml", FPSTR(faviconSvg));
  });
  web.on("/temperature-history", HTTP_GET, temperatureHistoryJson);
  if (!networkSpeedTest.begin()) Serial.println("SPEEDTEST: could not start transfer task");
  web.on("/api/network/speedtest", HTTP_GET, []() {
    if (fromSetupNetwork()) apActivity = millis();
    web.sendHeader("Cache-Control", "no-store");
    const String chunk = web.arg("chunk_kib");
    if (web.hasArg("chunk_kib") && chunk != "1" && chunk != "4" && chunk != "8" &&
        chunk != "16" && chunk != "32") {
      web.send(400, "text/plain; charset=utf-8", "Размер порции: 1, 4, 8, 16 или 32 КиБ.");
      return;
    }
    const size_t chunkBytes = chunk.isEmpty() ? 8192 : chunk.toInt() * 1024;
    const auto result = networkSpeedTest.start(web.client(), millis(), web.arg("power_save") != "keep",
                                               chunkBytes, web.completionFlag());
    if (result == NetworkSpeedTest::StartResult::Started) {
      web.detachCurrent();
      return;
    }
    if (result == NetworkSpeedTest::StartResult::Busy)
      web.send(409, "text/plain; charset=utf-8", "Замер занят.");
    else
      web.send(503, "text/plain; charset=utf-8", "Не удалось запустить замер скорости.");
  });
  web.on("/settings", HTTP_GET, settingsPage);
  web.on("/settings", HTTP_POST, submitSettings);
  web.on("/settings/send-light", HTTP_POST, submitSendLight);
  web.on("/settings/ntp", HTTP_POST, submitNtp);
  web.on("/settings/ntp/refresh", HTTP_POST, refreshNtp);
  web.on("/settings/ntp/status", HTTP_GET, ntpStatus);
  web.on("/settings/temperature", HTTP_POST, submitTemperatureSettings);
  web.on("/settings/controller", HTTP_POST, submitController);
  web.on("/settings/reset-stats", HTTP_POST, resetStats);
  web.on("/network", HTTP_GET, openForm);
  web.on("/network/ap", HTTP_POST, submitAccessPoint);
  web.on("/wifi", HTTP_GET, openForm);
  web.on("/wifi", HTTP_POST, submitWifi);
  web.on("/wifi/confirm", HTTP_POST, confirmNetwork);
  web.on("/wifi/scan", HTTP_POST, startWifiScan);
  web.on("/wifi/scan", HTTP_GET, wifiScanResults);
  Serial.println("SENSOR: web setup ready; hold BOOT to start AP");
  updateTemperature();
}

/** @brief Обслуживает кнопку, сеть, экран и датчик, передаёт показания фоновой задаче. */
void loop() {
  boot.tick();
  updateSetup();
  recoverWifi();
  if (!webStarted && (setupActive || connected())) {
    web.begin();
    webStarted = true;
  }
  if (webStarted) web.handleClient();
  NetworkTime::tick(connected() && !trialActive());
  updateScreen();
  updateTemperature();
  recordTemperatureHistory();
  ControllerProtocol::tick(controller, sensorTemperature, connected() && !trialActive(), uptimeSeconds());
  bool sentSuccessfully;
  if (ControllerProtocol::takeSendIndication(sentSuccessfully) && sendLightEnabled)
    StatusLight::flash(sentSuccessfully);
  StatusLight::tick(sendLightEnabled);
  delay(5);
}
