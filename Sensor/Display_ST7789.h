/** Подключение LCD Waveshare к ESP32-S3 и операции с окном ST7789. */

#pragma once
#include <Arduino.h>
#include <SPI.h>
#define LCD_WIDTH   172 /**< Ширина видимой области, пикс. */
#define LCD_HEIGHT  320 /**< Высота видимой области, пикс. */

#define SPIFreq                        80000000 /**< Частота SPI, Гц. */
#define EXAMPLE_PIN_NUM_MISO           -1 /**< Линия чтения SPI не подключена. */
#define EXAMPLE_PIN_NUM_MOSI           45 /**< GPIO передачи данных дисплею. */
#define EXAMPLE_PIN_NUM_SCLK           40 /**< GPIO тактовой линии SPI. */
#define EXAMPLE_PIN_NUM_LCD_CS         42 /**< GPIO выбора контроллера дисплея. */
#define EXAMPLE_PIN_NUM_LCD_DC         41 /**< GPIO выбора команды или данных. */
#define EXAMPLE_PIN_NUM_LCD_RST        39 /**< GPIO аппаратного сброса ST7789. */
#define EXAMPLE_PIN_NUM_BK_LIGHT       46 /**< GPIO управления подсветкой. */
#define Frequency       1000 /**< Частота ШИМ подсветки, Гц. */
#define Resolution      10 /**< Разрядность счётчика ШИМ, бит. */

#define VERTICAL   0 /**< Код вертикальной ориентации. */
#define HORIZONTAL 1 /**< Условие прямого порядка координат для окна LCD. */

#define Offset_X 34 /**< Смещение видимой области по X в памяти ST7789, пикс. */
#define Offset_Y 0 /**< Смещение видимой области по Y, пикс. */


/**
 * @brief Задаёт прямоугольное окно записи в память дисплея.
 * @param x1 Первая колонка.
 * @param y1 Первая строка.
 * @param x2 Последняя колонка включительно.
 * @param y2 Последняя строка включительно.
 */
void LCD_SetCursor(uint16_t x1, uint16_t y1, uint16_t x2,uint16_t y2);

/** @brief Настраивает линии управления, подсветку и контроллер дисплея. */
void LCD_Init(void);
/**
 * @brief Выбирает область для последовательной передачи пикселей.
 * @param Xstart Первая колонка, пикс.
 * @param Ystart Первая строка, пикс.
 * @param Xend Последняя колонка включительно, пикс.
 * @param Yend Последняя строка включительно, пикс.
 */
void LCD_SetCursor(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t  Yend);
/**
 * @brief Записывает прямоугольный фрагмент изображения.
 * @param Xstart Первая колонка, пикс.
 * @param Ystart Первая строка, пикс.
 * @param Xend Последняя колонка включительно, пикс.
 * @param Yend Последняя строка включительно, пикс.
 * @param color Пиксели RGB565 в порядке строк.
 */
void LCD_addWindow(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend, const uint16_t* color);

/** @brief Подключает вывод подсветки к генератору ШИМ. */
void Backlight_Init(void);
/**
 * @brief Устанавливает яркость подсветки.
 * @param Light Уровень от 0 до 100.
 */
void Set_Backlight(uint8_t Light);
