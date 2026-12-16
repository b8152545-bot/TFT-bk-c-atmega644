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
#include <stdint.h>
#include "rtc.h"
#include "i2c.h"

#define RTC_ADDR 0x68

static uint8_t bcd2dec(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }
static uint8_t dec2bcd(uint8_t d) { return ((d / 10) << 4) | (d % 10); }

uint8_t rtc_init(void) {
	uint8_t buf[1];
	return i2c_read_array(RTC_ADDR, 0x00, buf, 1);
}

uint8_t rtc_get_time(RTC_Time* t) {
	uint8_t buf[3];
	if (!i2c_read_array(RTC_ADDR, 0x00, buf, 3)) return 0;

	t->second = bcd2dec(buf[0] & 0x7F);
	t->minute = bcd2dec(buf[1] & 0x7F);

	if (buf[2] & 0x40) {
		// 12-часовой режим
		uint8_t h = bcd2dec(buf[2] & 0x1F);
		if (buf[2] & 0x20) { if (h != 12) h += 12; }
		else               { if (h == 12) h = 0; }
		t->hour = h;
	} else {
		t->hour = bcd2dec(buf[2] & 0x3F);
	}
	return 1;
}

uint8_t rtc_set_time(uint8_t h, uint8_t m, uint8_t s) {
	uint8_t buf[3];
	buf[0] = dec2bcd(s);
	buf[1] = dec2bcd(m);
	buf[2] = dec2bcd(h);        // 24-часовой режим
	return i2c_write_array(RTC_ADDR, 0x00, buf, 3);
}