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
#ifndef _POWER_H_
	#define _POWER_H_

	void power_n_light_status(void);
	void lcd_auto_bright(void);
	void speed_chime(void);
	void alarm_beep(uint8_t active, uint16_t dt);   // прерывистый сигнал аварии
	void power_off(void);
	void soft_reset(void);
	void apply_brightness(uint8_t lcd_val);
	uint8_t calc_target_bright(void);
	void beep_short(void);

#endif