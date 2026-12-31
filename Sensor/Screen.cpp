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

/** Построчная отрисовка интерфейса Nature, графика температуры и индикаторов связи. */

#include "Screen.h"
#include "Version.h"
#include "Display_ST7789.h"
#include "ScreenFont.h"
#include "NatureArt.h"
extern SPIClass LCDspi; /**< Экземпляр SPI драйвера дисплея для проверки запуска шины. */

namespace {
uint32_t idleMs = Screen::defaultTimeoutMinutes * 60000UL; /**< Задержка гашения в мс, ноль отключает таймер. */
constexpr uint16_t background = 0x0822; /**< Фон метки версии в RGB565. */
constexpr uint16_t foreground = 0xFFFF; /**< Цвет текста версии в RGB565. */
constexpr uint16_t accent = 0x5EBD; /**< Акцентный цвет RGB565, сейчас не используется. */
/**
 * @brief Упаковывает старшие биты каналов в формат дисплея.
 * @param rgb Цвет в формате 0xRRGGBB.
 * @return Пиксель с 5 битами красного, 6 зелёного и 5 синего.
 */
constexpr uint16_t rgb565(uint32_t rgb) {
  return ((rgb & 0xF80000) >> 8) | ((rgb & 0xFC00) >> 5) | ((rgb & 0xF8) >> 3);
}
uint16_t paper, /**< Фон сетевой панели. */ ink, /**< Основной текст сети. */ muted, /**< Второстепенные подписи. */ graphLine, /**< Линия графика. */ graphSurface, /**< Фон области показаний. */ signalRed, /**< Активные деления Wi-Fi. */ plotInk; /**< Цифры температуры и экстремумов. */
int lastScene = -1; /**< Индекс последней сцены, −1 до первой отрисовки. */
constexpr uint16_t signalGray = rgb565(0xADB3BA); /**< Цвет неактивных делений Wi-Fi и значка контроллера. */
constexpr char glyphs[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.- @,iensorv+/"; /**< Символы в порядке строк таблицы font. */
/** Маски пикселей по индексу символа и номеру строки от 0 до 6. */
constexpr uint8_t font[][7] = {
  {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
  {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
  {14,17,17,15,1,1,14},
  {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
  {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
  {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
  {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
  {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
  {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
  {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
  {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
  {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
  {0,0,0,0,0,6,6}, {0,0,0,31,0,0,0}, {0,0,0,0,0,0,0},
  {6,9,9,6,0,0,0}, {0,0,0,0,0,6,4},
  {4,0,12,4,4,4,14}, {0,0,14,17,31,16,14}, {0,0,30,17,17,17,17},
  {0,0,15,16,14,1,30}, {0,0,14,17,17,17,14}, {0,0,22,25,16,16,16}, {0,0,17,17,17,10,4}, {0,4,4,31,4,4,0}, {1,2,2,4,8,8,16}
};
static_assert(sizeof(font) / sizeof(font[0]) == sizeof(glyphs) - 1, "Font mismatch");

uint16_t pixels[LCD_WIDTH * 8]; /**< Рабочий буфер RGB565 по строкам, до восьми строк полной ширины. */
uint32_t awakeAt; /**< Метка последнего пробуждения, мс. */
bool awake; /**< Подсветка включена и можно обновлять изображение. */
/** Содержимое дисплея для определения необходимости перерисовки. */
enum class View { None, /**< Требуется полная отрисовка. */ Setup, /**< Параметры точки доступа. */ Readings /**< Измерения и состояние сети. */ };
View view = View::None; /**< Последний отображённый режим. */
String lastMode, lastAddress, lastHint; /**< Кэш заголовка режима, IP-адреса и подсказки для настройки. */
String lastTemperature; /**< Последний выведенный текст температуры. */
int32_t lastRssi; /**< Последний отображённый RSSI, дБм. */
bool lastControllerConnected; /**< Последнее отображённое состояние связи с контроллером. */
uint32_t lastGraphMinute; /**< Минута от запуска для сдвига графика при пропусках. */
uint32_t lastGraphAt; /**< Время новейшей выведенной точки, с от запуска. */
size_t lastGraphCount; /**< Число точек при последнем построении графика. */

/**
 * @brief Заполняет горизонтальную полосу блоками до восьми строк.
 * @param yStart Верхняя строка.
 * @param yEnd Нижняя строка включительно.
 * @param color Цвет RGB565.
 */
void fill(uint16_t yStart, uint16_t yEnd, uint16_t color) {
  for (uint16_t& pixel : pixels) {
    pixel = color;
  }
  for (uint16_t y = yStart; y <= yEnd; y += 8) {
    LCD_addWindow(0, y, LCD_WIDTH - 1, min<int>(y + 7, yEnd), pixels);
  }
}

/**
 * @brief Проверяет ширину знака пунктуации в растровом шрифте.
 * @param ch Выводимый символ.
 * @return true для точки или запятой.
 */
bool compactGlyph(char ch) {
  return ch == '.' || ch == ',';
}

/**
 * @brief Выводит растровую надпись, уменьшая масштаб до доступной ширины.
 * @param y Верхняя строка, пикс.
 * @param text Надпись.
 * @param scale Начальный целочисленный масштаб.
 * @param color Цвет символов RGB565.
 * @param surface Фоновый цвет RGB565.
 * @param centered Центрировать при отсутствии правого отступа.
 * @param rightMargin Отступ справа в пикселях, −1 отключает привязку.
 */
void drawText(uint16_t y, const String& text, uint8_t scale, uint16_t color,
              uint16_t surface = background, bool centered = true, int rightMargin = -1) {
  if (text.isEmpty()) return;
  uint16_t units = 0;
  for (char ch : text) units += compactGlyph(ch) ? 3 : 6;
  while (scale > 1 && units * scale > LCD_WIDTH - 18) --scale;
  const uint16_t width = units * scale;
  if (width > LCD_WIDTH - 18) return;
  const uint16_t left = rightMargin >= 0 ? LCD_WIDTH - width - rightMargin : centered ? (LCD_WIDTH - width) / 2 : 12;

  for (uint8_t row = 0; row < 7; ++row) {
    uint16_t x = 0;
    for (char ch : text) {
      const char* glyph = strchr(glyphs, ch);
      const uint8_t bits = glyph && ch ? font[glyph - glyphs][row] : 0;
      const uint8_t start = compactGlyph(ch) ? 2 : 0;
      const uint8_t columns = compactGlyph(ch) ? 3 : 6;
      for (uint8_t column = start; column < start + columns; ++column) {
        const uint16_t pixel = bits & (16 >> column) ? color : surface;
        for (uint8_t repeat = 0; repeat < scale; ++repeat) pixels[x++] = pixel;
      }
    }
    for (uint8_t repeat = 0; repeat < scale; ++repeat) {
      const uint16_t line = y + row * scale + repeat;
      LCD_addWindow(left, line, left + width - 1, line, pixels);
    }
  }
}

/**
 * @brief Суммирует ширину известных символов до масштабирования.
 * @param font Описание шрифта.
 * @param text Измеряемая строка.
 * @return Ширина в пикселях.
 */
uint16_t textWidth(const ScreenFont::Font& font, const String& text) {
  uint16_t width = 0;
  for (char ch : text) {
    const char* symbol = strchr(font.symbols, ch);
    if (symbol && ch) width += font.widths[symbol - font.symbols];
  }
  return width;
}

/**
 * @brief Масштабирует и выводит сглаженные символы по строкам.
 * @param font Таблицы метрик и прозрачности.
 * @param text Выводимая строка.
 * @param y Верхняя строка, пикс.
 * @param color Цвет текста RGB565.
 * @param surface Цвет фона RGB565.
 * @param left Левая граница, отрицательное значение задаёт центрирование.
 * @param maxWidth Ограничение ширины, пикс.
 * @param maxHeight Ограничение высоты, пикс.
 * @param widthPercent Масштаб ширины в процентах.
 */
void drawSmooth(const ScreenFont::Font& font, const String& text, int y, uint16_t color,
                uint16_t surface, int left = -1, int maxWidth = LCD_WIDTH - 18, int maxHeight = 255,
                int widthPercent = 100) {
  const int sourceWidth = textWidth(font, text);
  if (!sourceWidth) return;
  const int width = min(sourceWidth * widthPercent / 100, maxWidth);
  const int height = max(1, min(maxHeight, int(font.height) * width / sourceWidth));
  if (left < 0) left = (LCD_WIDTH - width) / 2;

  uint16_t palette[16]; /**< Цвета по четырёхбитному индексу покрытия от фона до цвета текста. */
  for (int alpha = 0; alpha < 16; ++alpha) {
    /**
     * @brief Смешивает один канал с учётом покрытия пикселя.
     * @param base Канал фона.
     * @param target Канал переднего плана.
     * @return Округлённое значение канала.
     */
    const auto blend = [alpha](int base, int target) { return (base * (15 - alpha) + target * alpha + 7) / 15; };
    palette[alpha] = (blend(surface >> 11, color >> 11) << 11) |
                                (blend((surface >> 5) & 63, (color >> 5) & 63) << 5) |
                                blend(surface & 31, color & 31);
  }

  int sourceX = 0;
  for (char ch : text) {
    const char* symbol = strchr(font.symbols, ch);
    if (!symbol || !ch) continue;
    const size_t glyph = symbol - font.symbols;
    const int glyphWidth = font.widths[glyph];
    const int x = left + sourceX * width / sourceWidth;
    sourceX += glyphWidth;
    // Границы считаются от общего начала строки, чтобы не накапливать ошибку округления.
    const int outputWidth = left + sourceX * width / sourceWidth - x;
    if (!outputWidth) continue;
    const uint8_t* data = font.pixels + font.offsets[glyph];
    for (int row = 0; row < height; ++row) {
      const int sourceRow = row * font.height / height;
      for (int column = 0; column < outputWidth; ++column) {
        const int index = sourceRow * glyphWidth + column * glyphWidth / outputWidth;
        const uint8_t packed = data[index / 2];
        const uint8_t alpha = index % 2 ? packed & 15 : packed >> 4;
        pixels[(row % 8) * outputWidth + column] = palette[alpha];
      }
      if (row % 8 == 7 || row + 1 == height) {
        LCD_addWindow(x, y + row - row % 8, x + outputWidth - 1, y + row, pixels);
      }
    }
  }
}

/** @brief Рисует версию прошивки в правой части пейзажа. */
void versionTag() {
  for (int i=0; i<26*13; ++i) pixels[i]=background;
  LCD_addWindow(138,76,163,88,pixels);
  drawText(79, SENSOR_VERSION, 1, foreground, background, false, 12);
}

/**
 * @brief Выводит пейзаж с версией и выбирает цвета остальных областей.
 * @param scene Индекс сцены от 0 до 3.
 */
void banner(int scene) {
  const uint16_t* images[] = {Art::day, Art::cold, Art::warm, Art::night}; /**< Пейзажи по индексу сцены в порядке день, холод, тепло, ночь. */
  LCD_addWindow(0,0,171,93,images[scene]);
  versionTag();
  const bool dark = scene == 3;
  /** Цвета каждой сцены по столбцам — фон графика, текст, линия и нижняя панель. */
  const uint32_t colors[][4] = {
    {0xf7fcf9,0x113d33,0x048564,0xdfefe8}, {0xf4faff,0x163853,0x1779ae,0xdeedf7},
    {0xfff9f0,0x642a22,0xc64b23,0xffead2}, {0x182545,0xf2f7ff,0x7dded7,0x0e1933}};
  graphSurface=rgb565(colors[scene][0]);
  plotInk=rgb565(colors[scene][1]);
  graphLine=rgb565(colors[scene][2]);
  paper=rgb565(colors[scene][3]);
  ink=dark ? rgb565(0xcce8ff) : rgb565(0x15365b);
  muted=dark ? rgb565(0xb3caec) : rgb565(0x47616b);
  signalRed=rgb565(dark ? 0xff8776 : 0x901f2b);
}

/**
 * @brief Центрирует крупные цифры с учётом места для единиц измерения.
 * @param value Подготовленное показание либо прочерки.
 */
void drawTemperature(const String& value) {
  fill(94, 155, graphSurface);
  int width=min(128,int(textWidth(ScreenFont::Temperature,value)));
  int left=(LCD_WIDTH-width-22)/2;
  drawSmooth(ScreenFont::Temperature,value,102,plotInk,graphSurface,left,width,47);
  // Знак градуса и буква C строятся отдельно от цифрового шрифта.
  for(int y=0;y<16;++y) for(int x=0;x<20;++x) {
    int a=(x-3)*(x-3)+(y-3)*(y-3);
    int b=(x-14)*(x-14)*3+(y-8)*(y-8)*2;
    pixels[y*20+x]=((a>=3 && a<=10)||(b>=55 && b<=112 && (x<17 || abs(y-8)>4))) ? plotInk : graphSurface;
  }
  LCD_addWindow(left+width+2,104,left+width+21,119,pixels);
}

/**
 * @brief Рисует параметры настройки на дневном фоне.
 * @param mode Заголовок режима.
 * @param address Адрес веб-интерфейса.
 * @param hint Имя сети или подсказка.
 */
void renderSetup(const String& mode, const String& address, const String& hint) {
  banner(0);
  fill(94,319,graphSurface);
  drawText(125, mode, 2, graphLine,graphSurface);
  drawText(164, hint, 2, plotInk,graphSurface);
  drawSmooth(ScreenFont::Network,address,209,plotInk,graphSurface);
  drawText(266,"OPEN BROWSER",2,graphLine,graphSurface);
}

/**
 * @brief Строит сглаженный график в скользящем временном окне.
 * @param history История от старых точек к новым.
 * @param now Время работы, с.
 */
void drawGraph(const TemperatureHistory& history, uint32_t now) {
  constexpr int left = 10;
  constexpr int top = 174;
  constexpr int width = LCD_WIDTH - 2 * left;
  constexpr int height = 51;
  float columns[width]; /**< Координата линии по столбцу, −1 означает отсутствие данных. */
  for (auto& row : columns) row = -1;

  float lowest = INFINITY;
  float highest = -INFINITY;
  for (size_t i = 0; i < history.size(); ++i) {
    const auto& point = history.at(i);
    if (now - point.time > TemperatureHistory::windowSeconds) continue;
    lowest = min(lowest, point.celsius);
    highest = max(highest, point.celsius);
  }
  // Запас по вертикали сохраняет масштаб даже при постоянной температуре.
  if (!isfinite(lowest)) {
    fill(top, top + height - 1, graphSurface);
    return;
  }
  const float padding = max(0.5f, (highest - lowest) * 0.1f);
  const float span = highest - lowest + 2 * padding;
  int previousX = -1;
  float previousY = 0;
  uint32_t previousTime = 0;
  for (size_t i = 0; i < history.size(); ++i) {
    const auto& point = history.at(i);
    const uint32_t age = now - point.time;
    if (age > TemperatureHistory::windowSeconds) continue;
    const int x = (TemperatureHistory::windowSeconds - age) * (width - 1) / TemperatureHistory::windowSeconds;
    const float y = height - 2 - (point.celsius - lowest + padding) / span * (height - 4);
    columns[x] = y;
    // Промежутки длиннее полутора интервалов оставляем разрывами.
    if (previousX >= 0 && point.time - previousTime <= TemperatureHistory::intervalSeconds * 3 / 2) {
      for (int col = previousX + 1; col < x; ++col) {
        columns[col] = previousY + (y - previousY) * (col - previousX) / (x - previousX);
      }
    }
    previousX = x;
    previousY = y;
    previousTime = point.time;
  }
  uint16_t shades[16]; /**< Цвет линии по степени покрытия пикселя от 0 до 15. */
  for (int alpha = 0; alpha < 16; ++alpha) {
    /**
     * @brief Смешивает один канал с учётом покрытия пикселя.
     * @param base Канал фона.
     * @param target Канал переднего плана.
     * @return Округлённое значение канала.
     */
    const auto blend = [alpha](int base, int target) { return (base * (15 - alpha) + target * alpha + 7) / 15; };
    shades[alpha] = (blend(graphSurface >> 11, graphLine >> 11) << 11) |
                             (blend((graphSurface >> 5) & 63, (graphLine >> 5) & 63) << 5) |
                              blend(graphSurface & 31, graphLine & 31);
  }
  for (int row = 0; row < height; ++row) {
    for (int x = 0; x < width; ++x) {
      float coverage = 0;
      if (columns[x] >= 0) {
        const float adjacent = x > 0 && columns[x - 1] >= 0 ? columns[x - 1] : columns[x];
        const float topY = min(adjacent, columns[x]);
        const float bottomY = max(adjacent, columns[x]);
        const float distance = max(topY - row, max(float(row) - bottomY, 0.0f));
        coverage = constrain(1.5f - distance, 0.0f, 1.0f);
      }
      if (x == previousX && fabsf(row - previousY) <= 2) coverage = 1;
      int shade=int(coverage * 15 + 0.5f);
      if (columns[x]>=0 && row>columns[x]) shade=max(shade, 4*(height-row)/height);
      if (row%16==9 && x%5<3) shade=max(shade, 2);
      pixels[x] = shades[shade];
    }
    LCD_addWindow(left, top + row, left + width - 1, top + row, pixels);
  }
}

/**
 * @brief Выводит минимум и максимум только для видимой части графика.
 * @param history Измерения с метками времени.
 * @param now Время работы, с.
 */
void drawExtremes(const TemperatureHistory& history, uint32_t now) {
  float lowest = INFINITY;
  float highest = -INFINITY;
  for (size_t i = 0; i < history.size(); ++i) {
    const auto& point = history.at(i);
    if (now - point.time > TemperatureHistory::windowSeconds) continue;
    lowest = min(lowest, point.celsius);
    highest = max(highest, point.celsius);
  }
  String minimum = isfinite(lowest) ? String(lowest, 1) : String("--");
  String maximum = isfinite(highest) ? String(highest, 1) : String("--");
  minimum.replace('.', ',');
  maximum.replace('.', ',');
  fill(226,257,graphSurface);
  drawSmooth(ScreenFont::Label,"MIN",235,muted,graphSurface,9,23);
  drawSmooth(ScreenFont::Value,minimum,231,plotInk,graphSurface,35,46);
  drawSmooth(ScreenFont::Label,"MAX",235,muted,graphSurface,89,24);
  drawSmooth(ScreenFont::Value,maximum,231,plotInk,graphSurface,116,46);
}

/**
 * @brief Рисует схему связи рядом с IP-адресом.
 * @param connected Активный цвет при связи, серый при её отсутствии.
 */
void drawControllerIcon(bool connected) {
  constexpr int size = 20;
  const uint16_t color = connected ? ink : signalGray;
  for (int i = 0; i < size * size; ++i) pixels[i] = paper;
  /**
   * @brief Заполняет прямоугольный штрих значка в локальном буфере.
   * @param x1 Левая граница.
   * @param y1 Верхняя граница.
   * @param x2 Правая граница.
   * @param y2 Нижняя граница.
   */
  auto line = [&](int x1, int y1, int x2, int y2) {
    for (int y = y1; y <= y2; ++y)
      for (int x = x1; x <= x2; ++x) pixels[y * size + x] = color;
  };
  line(7, 0, 12, 1); line(7, 6, 12, 7);
  line(7, 2, 8, 5); line(11, 2, 12, 5);
  line(9, 8, 10, 10); line(3, 10, 16, 11);
  line(3, 11, 4, 13); line(15, 11, 16, 13);
  line(0, 13, 7, 14); line(0, 18, 7, 19);
  line(0, 15, 1, 17); line(6, 15, 7, 17);
  line(12, 13, 19, 14); line(12, 18, 19, 19);
  line(12, 15, 13, 17); line(18, 15, 19, 17);
  LCD_addWindow(141, 263, 160, 282, pixels);
}

/**
 * @brief Обновляет нижнюю панель с IP, RSSI и индикаторами связи.
 * @param address Адрес станции или пустая строка.
 * @param rssi Уровень сигнала, дБм.
 * @param controllerConnected Признак связи с контроллером.
 */
void drawNetwork(const String& address, int32_t rssi, bool controllerConnected) {
  fill(258, LCD_HEIGHT - 1, paper);
  drawSmooth(ScreenFont::Network, address.isEmpty() ? String("--") : address, 267, ink, paper, 11, 125);
  drawControllerIcon(controllerConnected);
  drawSmooth(ScreenFont::Network, address.isEmpty() ? String("--") : String(rssi) + " dBm", 295, ink, paper, 11, 105);
  const int thresholds[] = {-85, -75, -65, -55, -45}; /**< Порог включения каждого деления слева направо, дБм. */
  for (int bar = 0; bar < 5; ++bar) {
    const uint16_t color = !address.isEmpty() && rssi >= thresholds[bar] ? signalRed : signalGray;
    const int height = 5 + 3 * bar;
    for (int i = 0; i < 5 * height; ++i) pixels[i] = color;
    LCD_addWindow(123 + 8 * bar, 310 - height, 127 + 8 * bar, 309, pixels);
  }
  if (address.isEmpty()) drawText(312, "HOLD BOOT", 1, muted, paper, false);
}
}

/** @brief Запускает ST7789, выводит фон самотеста и включает подсветку. */
void Screen::begin() {
  LCD_Init();
  if (LCDspi.bus()) { LCD_addWindow(0,0,171,276,Art::boot); versionTag(); }
  wake();
}

/**
 * @brief Проверяет наличие дескриптора SPI без чтения регистров LCD.
 * @return true при инициализированной шине.
 */
bool Screen::spiReady() { return LCDspi.bus()!=nullptr; }

/**
 * @brief Обновляет только изменившийся кадр стартовой диагностики.
 * @param states Коды проверок SPI, памяти, датчика, Wi-Fi и контроллера.
 * @param message Индекс сообщения самотеста.
 * @param seconds Секунды до перехода, 0 во время проверки.
 */
void Screen::selfTest(const int* states, int message, int seconds) {
  static int previous=-1; /**< Ключ предыдущего кадра, −1 до первого вызова. */
  int key=message*10+seconds;
  int done=0;
  // Четыре состояния каждой проверки занимают один разряд по основанию 4.
  bool failed=false;
  for(int i=0;i<5;++i){
    key=key*4+states[i];
    if(states[i]) ++done;
    if(states[i]==2) failed=true;
  }
  if(key==previous || !spiReady()) return;
  previous=key;
  const uint16_t* marks[]={Art::pending,Art::ok,Art::fail,Art::skip}; /**< Значки по коду проверки от ожидания до пропуска. */
  for(int i=0;i<5;++i) LCD_addWindow(110,139+i*26,160,159+i*26,marks[states[i]]);
  drawText(109,String(done)+" / 5",1,rgb565(0x43766a),rgb565(0xf7fcf9),false,12);
  for(int i=0;i<148*4;++i)
    pixels[i]=i%148<done*148/5 ? rgb565(failed?0xcc5638:0x099d76) : rgb565(0xd7e8e1);
  LCD_addWindow(12,127,159,130,pixels);
  /** Нижняя строка по индексу результата самотеста. */
  const uint16_t* messages[]={Art::message0,Art::message1,Art::message2,Art::message3,
    Art::message4,Art::message5,Art::message6,Art::message7};
  const uint16_t* timers[]={Art::wait,Art::bad1,Art::bad2,Art::bad3,Art::bad4,Art::bad5,Art::good1,Art::good2}; /**< Ожидание, затем 1–5 с при ошибке и 1–2 с при успехе. */
  LCD_addWindow(0,277,171,299,messages[message]);
  LCD_addWindow(0,300,171,319,message==6 ? Art::hold : timers[seconds && !failed ? seconds+5 : seconds]);
}

/** @brief Сбрасывает таймер и после сна запрашивает полную перерисовку. */
void Screen::wake() {
  awakeAt = millis();
  if (!awake) {
    awake = true;
    view = View::None;
    Set_Backlight(90);
    Serial.println("DISPLAY: backlight on");
  }
}

/**
 * @brief Переводит интервал подсветки в миллисекунды.
 * @param minutes Время в минутах, 0 оставляет экран включённым.
 */
void Screen::setTimeoutMinutes(uint8_t minutes) {
  idleMs = minutes * 60000UL;
}

/** @brief Отключает ШИМ подсветки по таймеру без остановки измерений. */
void Screen::tick() {
  if (awake && idleMs && millis() - awakeAt >= idleMs) {
    Set_Backlight(0);
    awake = false;
    Serial.println("DISPLAY: backlight off by timer");
  }
}

/**
 * @brief Перерисовывает экран настройки при изменении его содержимого.
 * @param mode Заголовок режима.
 * @param address Адрес веб-интерфейса.
 * @param hint Имя сети или подсказка.
 */
void Screen::showSetup(const String& mode, const String& address, const String& hint) {
  if (!awake || (view == View::Setup && mode == lastMode && address == lastAddress && hint == lastHint)) return;
  // Обратный отсчёт меняет только заголовок, пейзаж перерисовывать не нужно.
  if (view == View::Setup && address == lastAddress && hint == lastHint) {
    lastMode = mode;
    fill(125,138,graphSurface);
    drawText(125,mode,2,graphLine,graphSurface);
    return;
  }
  view = View::Setup;
  lastMode = mode;
  lastAddress = address;
  lastHint = hint;
  renderSetup(mode, address, hint);
}

/**
 * @brief Сравнивает данные с кэшем и обновляет изменившиеся области LCD.
 * @param temperature Температура в °C или NAN.
 * @param address IP станции, пустая строка без связи.
 * @param rssi Уровень Wi-Fi, дБм.
 * @param history История измерений.
 * @param now Время работы, с.
 * @param controllerConnected Получено недавнее подтверждение передачи.
 * @param scene Индекс пейзажа и палитры.
 * @param trend Строка изменения температуры за час.
 */
void Screen::showReadings(float temperature, const String& address, int32_t rssi,
                          const TemperatureHistory& history, uint32_t now, bool controllerConnected, int scene, const String& trend) {
  if (!awake) return;
  const bool firstDraw = view != View::Readings || lastScene!=scene;
  view = View::Readings;
  if (firstDraw) {
    lastScene=scene;
    banner(scene);
    fill(94,257,graphSurface);
  }
  static String lastTrend; /**< Последнее выведенное изменение температуры за час. */
  if(firstDraw || trend!=lastTrend){
    fill(156,173,graphSurface);
    drawText(160,"2H",1,muted,graphSurface,false);
    if(trend.length()) drawText(160,trend+" @C/H",1,muted,graphSurface,false,10);
    lastTrend=trend;
  }
  String value = isfinite(temperature) ? String(temperature, 1) : String("--");
  value.replace('.', ',');
  if (firstDraw || value != lastTemperature) {
    drawTemperature(value);
    lastTemperature = value;
  }
  const uint32_t newest = history.size() ? history.at(history.size() - 1).time : 0;
  // После заполнения кольца его размер неизменен, сдвиг определяем по метке точки.
  if (firstDraw || newest != lastGraphAt || history.size() != lastGraphCount ||
      now / TemperatureHistory::intervalSeconds != lastGraphMinute) {
    lastGraphMinute = now / TemperatureHistory::intervalSeconds;
    drawGraph(history, now);
    drawExtremes(history, now);
    lastGraphAt = newest;
    lastGraphCount = history.size();
  }
  if (firstDraw || address != lastAddress || rssi != lastRssi || controllerConnected != lastControllerConnected) {
    drawNetwork(address, rssi, controllerConnected);
    lastAddress = address;
    lastRssi = rssi;
    lastControllerConnected = controllerConnected;
  }
}
