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
// textutils.c

#include <stdint.h>
#include <stdlib.h>

#include "textutils.h"
#include "oled.h"
#include "fonts.h"

uint8_t fmt_s(char* buf, int16_t v, uint8_t width) {
	char temp[8];
	uint8_t n = 0;
	if (v < 0) { temp[n++] = '-'; v = -v; }
	ltoa((long)v, temp + n, 10);
	while (temp[n]) n++;
	temp[n] = 0;

	uint8_t pad = (width > n) ? (width - n) : 0;
	uint8_t i = 0;
	while (pad--) { buf[i++] = ' '; }
	for (uint8_t j = 0; j < n; j++) { buf[i++] = temp[j]; }
	buf[i] = 0;
	return i;
}

uint8_t fmt_1dec(char* buf, int16_t v10, uint8_t width) {
	uint8_t neg = 0;
	if (v10 < 0) { neg = 1; v10 = -v10; }
	uint16_t whole = v10 / 10;
	uint8_t  frac  = v10 % 10;

	char temp[10];
	uint8_t n = 0;
	if (neg) { temp[n++] = '-'; }
	ltoa((long)whole, temp + n, 10);
	while (temp[n]) n++;
	temp[n++] = '.';
	temp[n++] = '0' + frac;
	temp[n] = 0;

	uint8_t pad = (width > n) ? (width - n) : 0;
	uint8_t i = 0;
	while (pad--) { buf[i++] = ' '; }
	for (uint8_t j = 0; j < n; j++) { buf[i++] = temp[j]; }
	buf[i] = 0;
	return i;
}

uint8_t fmt_2dec(char* buf, int16_t v100, uint8_t width) {
	uint8_t neg = 0;
	if (v100 < 0) { neg = 1; v100 = -v100; }
	uint16_t whole = v100 / 100;
	uint8_t d1 = (v100 / 10) % 10;
	uint8_t d2 = v100 % 10;

	char temp[12];
	uint8_t n = 0;
	if (neg) { temp[n++] = '-'; }
	ltoa((long)whole, temp + n, 10);
	while (temp[n]) n++;
	temp[n++] = '.';
	temp[n++] = '0' + d1;
	temp[n++] = '0' + d2;
	temp[n] = 0;

	uint8_t pad = (width > n) ? (width - n) : 0;
	uint8_t i = 0;
	while (pad--) { buf[i++] = ' '; }
	for (uint8_t j = 0; j < n; j++) { buf[i++] = temp[j]; }
	buf[i] = 0;
	return i;
}

uint8_t str_width(const char* str, uint8_t size) {
	uint8_t total = 0;
	for (uint8_t i = 0; i < size; i++) {
		uint8_t w = oled_get_char_width(str[i]);
		if (w) { total += (w + FontSpace); }
	}
	if (total >= FontSpace) { total -= FontSpace; }
	return total;
}

void str_left(uint8_t x, uint8_t y_top, const char* str, uint8_t size) {
	for (uint8_t i = 0; i < size; i++) {
		uint8_t w = oled_print_char(x, y_top, str[i]);
		if (w) { x += (w + FontSpace); }
	}
}

void str_right(uint8_t x_right, uint8_t y_top, const char* str, uint8_t size) {
	uint8_t L = str_width(str, size);
	uint8_t x = x_right - L;
	for (uint8_t i = 0; i < size; i++) {
		uint8_t w = oled_print_char(x, y_top, str[i]);
		if (w) { x += (w + FontSpace); }
	}
}