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
// textutils.h — утилиты форматирования и вывода текста на OLED.

#ifndef _TEXTUTILS_H_
	#define _TEXTUTILS_H_

	#include <stdint.h>

	// Знаковое целое, с левым дополнением пробелами до width.
	uint8_t fmt_s(char* buf, int16_t v, uint8_t width);

	// Значение ×10 (v10=138 → "13.8"), с левым дополнением.
	uint8_t fmt_1dec(char* buf, int16_t v10, uint8_t width);

	// Значение ×100 (v100=145 → "1.45"), с левым дополнением.
	uint8_t fmt_2dec(char* buf, int16_t v100, uint8_t width);

	// Строковая ширина в пикселях (по текущему шрифту).
	uint8_t str_width(const char* str, uint8_t size);

	// Вывод с левым выравниванием.
	void str_left(uint8_t x, uint8_t y_top, const char* str, uint8_t size);

	// Вывод с правым выравниванием (x_right = правый край текста).
	void str_right(uint8_t x_right, uint8_t y_top, const char* str, uint8_t size);

#endif