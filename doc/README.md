# Документация WiFi Sensor

## Плата

Используется Waveshare ESP32-S3-LCD-1.47B. Файлы в этой папке
соответствуют версии с индексом B.

- [Распиновка разъёмов от Waveshare](ESP32-S3-LCD-1.47B-pinout.jpg)
- [Принципиальная схема платы](ESP32-S3-LCD-1.47B-schematic.pdf)
- [Паспорт ESP32-S3](ESP32-S3-datasheet.pdf)
- [Паспорт DS18B20](DS18B20-datasheet.pdf)
- [Схема подключения DS18B20](DS18B20-connection.svg)
- [Схема подключения PNG](DS18B20-connection.png)

## Подключение датчика

Прошивка использует GPIO2 для DQ. Подключите VDD к 3V3,
GND к GND, DQ к GPIO2. Установите резистор 4,7 кОм между DQ и 3V3.
Перед подключением отключите питание платы.

На фотографии Waveshare разъёмов USB расположен сверху. На левой
гребёнке сверху вниз идут 5V, GND, 3V3, GP0, GP2, GP3, GP4, GP5, GP6.
Для схемы используйте 3V3, GND и GP2.

Для корпуса TO-92 назначение выводов смотрите на рисунке
Pin Configuration в паспорте DS18B20 с учётом указанного вида.
Цвета проводов герметичных датчиков зависят от изготовителя.

## GPIO, занятые платой

| Назначение | GPIO |
| --- | --- |
| LCD MOSI | 45 |
| LCD SCLK | 40 |
| LCD CS | 42 |
| LCD DC | 41 |
| LCD RESET | 39 |
| LCD подсветка | 46 |
| RGB-светодиод | 38 |
| microSD CMD | 15 |
| microSD SCK | 14 |
| microSD D0 / D1 / D2 / D3 | 16 / 18 / 17 / 21 |
| BOOT | 0 |
| DS18B20 в этом проекте | 2 |

Назначение остальных контактов разъёмов показано на изображении
распиновки Waveshare. Перед использованием GPIO учитывайте функции
платы и ограничения загрузочных выводов ESP32-S3.

## Источники

- [Waveshare Wiki](https://www.waveshare.com/wiki/ESP32-S3-LCD-1.47B) — таблицы GPIO.
- [Waveshare, страница платы](https://www.waveshare.com/esp32-s3-lcd-1.47b.htm) — изображение распиновки.
- [Схема Waveshare](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B_schematic_diagram.pdf).
- [Паспорт ESP32-S3, копия Waveshare](https://files.waveshare.com/wiki/common/Esp32-s3_datasheet_en.pdf).
- [DS18B20, паспорт Maxim на зеркале Adafruit](https://cdn-shop.adafruit.com/datasheets/DS18B20.pdf).
- [Analog Devices, подключение 1-Wire](https://www.analog.com/en/resources/technical-articles/interfacing-the-ds18x20ds1822-1wire-temperature-sensor-in-a-microcontroller-environment.html).
