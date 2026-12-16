/*
 * TFT-BK-C (ATmega644P) — бортовой компьютер (БК) для SECU-3.
 *
 * Copyright (C) 2026 borisboris
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Это свободное ПО: его можно распространять и/или изменять на условиях
 * GNU General Public License версии 3 (или более поздней), см. файл LICENSE.
 * Поставляется «КАК ЕСТЬ», без каких-либо гарантий.
 *
 * Проект является доработкой БК Kosh (SECU-3_BK_12864_v2, GPL-3.0).
 * Оригинал: https://secu-3.org/forum/viewtopic.php?t=2332
 *          https://github.com/KoshAlmaron/SECU-3_BK_12864_v2
 */
// Макросы.

#ifndef _MACROS_H_
	#define _MACROS_H_

	#define MIN(a, b) ((a)<(b)?(a):(b))
	#define MAX(a, b) ((a)>(b)?(a):(b))
	#define ABS(x) ((x)>0?(x):-(x))
	#define CONSTRAIN(amt, low, high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))

	#define BITREAD(value, bit) (((value) >> (bit)) & 0x01)

	// Макросы для работы с целыми портами.
	#define SET_PORT_MODE(port, data) (DDR ## port = data)
	#define PORT_WRITE(port, data) (PORT ## port= data)
	#define PORT_TOGGLE(port) ((PORT ## port) = ~(PORT ## port))
	#define PORT_READ(port) PIN ## port

	// Макросы для работы с конкретным выводом.
	#define SET_PIN_MODE_OUTPUT(ARGS) _SET_PIN_MODE_OUTPUT(ARGS)
	#define _SET_PIN_MODE_OUTPUT(port, pin) DDR ## port |= (1 << pin)

	#define SET_PIN_MODE_INPUT(ARGS) _SET_PIN_MODE_INPUT(ARGS)
	#define _SET_PIN_MODE_INPUT(port, pin) DDR ## port &= ~(1 << pin)

	#define SET_PIN_HIGH(ARGS) _SET_PIN_HIGH(ARGS)
	#define _SET_PIN_HIGH(port, pin) (PORT ## port |= (1 << pin))

	#define SET_PIN_LOW(ARGS) _SET_PIN_LOW(ARGS)
	#define _SET_PIN_LOW(port, pin) ((PORT ## port) &= ~(1 << (pin)))

	#define PIN_TOGGLE(ARGS) _PIN_TOGGLE(ARGS)
	#define _PIN_TOGGLE(port, pin) (PORT ## port) ^= (1 << (pin))

	#define PIN_READ(ARGS) _PIN_READ(ARGS)
	#define _PIN_READ(port, pin) (PIN ## port & (1 << pin))

	//=============================================================================
	//=========================== Цвета RGB565 (TFT) ==============================
	//=============================================================================
	// Формат: RRRRR GGGGGG BBBBB (5-6-5 бит)
	// Использование: color_box(x, y, w, h, COLOR_GREEN);

	// ---- Базовые ----
	#define COLOR_BLACK         0x0000
	#define COLOR_WHITE         0xFFFF
	#define COLOR_RED           0xF800
	#define COLOR_GREEN         0x07E0
	#define COLOR_BLUE          0x001F

	// ---- Смешанные ----
	#define COLOR_YELLOW        0xFFE0
	#define COLOR_CYAN          0x07FF
	#define COLOR_MAGENTA       0xF81F
	#define COLOR_ORANGE        0xFD20
	#define COLOR_PINK          0xF81F
	#define COLOR_PURPLE        0x8010
	#define COLOR_BROWN         0xA145

	// ---- Оттенки ----
	#define COLOR_DARK_GREEN    0x03E0
	#define COLOR_LIGHT_GREEN   0x87F0
	#define COLOR_NAVY          0x0010
	#define COLOR_SKY_BLUE      0x5D1C
	#define COLOR_LIME          0xAFE5
	#define COLOR_GOLD          0xFEA0

	// ---- Серые ----
	#define COLOR_GRAY          0x8410   // средний серый
	#define COLOR_DARK_GRAY     0x4208   // тёмно-серый
	#define COLOR_LIGHT_GRAY    0xC618   // светло-серый

	// ---- Специальные (для проекта) ----
	#define COLOR_ALARM_BG      0xF800   // фон аварии (красный)
	#define COLOR_ALARM_FG      0xFFFF   // текст аварии (белый)
	#define COLOR_CURSOR        0x07E0   // курсор меню (зелёный)
	#define COLOR_ACTIVE        0xFFE0   // активный пункт (жёлтый)

#endif
/*
	https://we.easyelectronics.ru/Soft/preprocessor-c.html
	Если параметры макроса непосредственно те токены, что нам нужно склеить,
	то всё сработает как надо. Если-же это макросы, которые сначала нужно раскрыть,
	то придется вводить еще один вспомогательный макрос,
	который сначала развернёт параметры и передаст их следующему макросу.
*/