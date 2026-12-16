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
#ifndef _DS18B20_H_
	#define _DS18B20_H_

	#include <stdint.h>

	void    ds18b20_init(void);
	void    ds18b20_poll(void);              // вызывать каждые ~100 мс
	int16_t ds18b20_get_temp_x16(void);      // температура × 16 (для точности)
	uint8_t ds18b20_is_valid(void);          // 1 = хотя бы раз успешно прочитали

#endif