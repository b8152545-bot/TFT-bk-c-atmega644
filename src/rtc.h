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
#ifndef _RTC_H_
	#define _RTC_H_
	#include <stdint.h>

	typedef struct {
		uint8_t hour;
		uint8_t minute;
		uint8_t second;
	} RTC_Time;

	uint8_t rtc_init(void);          // 1 = OK, 0 = нет ответа
	uint8_t rtc_get_time(RTC_Time* t);
	uint8_t rtc_set_time(uint8_t h, uint8_t m, uint8_t s);

#endif