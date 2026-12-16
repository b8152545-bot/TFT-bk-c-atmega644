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
// fonts.h
#ifndef _FONTS_H_
	#define _FONTS_H_

	#include <stdint.h>
	#include <avr/pgmspace.h>

	extern const uint8_t u8g2_font_haxrcorp4089_tn[];
	extern const uint8_t u8g2_font_pxplusibmvga8_tn[];
	extern const uint8_t u8g2_font_helvB08_tr[];
	extern const uint8_t u8g2_font_helvB10_tn[];
	extern const uint8_t u8g2_font_helvB12_tn[];

#endif