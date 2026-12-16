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
// Экраны БК.

#ifndef _DISPLAY_H_
	#define _DISPLAY_H_

	void draw_init();
	void draw_lcd_main();
	void draw_lcd_second();
	void draw_lcd_acceleration();
	void draw_lcd_ce_errors();
	void draw_lcd_no_signal();
	void draw_screen_change();
	void draw_finish();
	void lcd_acceleration(void);
	void draw_fuel_tank_calibration(void);
	void draw_oil_pressure_calibration(void);
	void draw_time_set(void);
	void draw_tm1637(void);
	void draw_tm1637_settings(void);
	void draw_menu_settings(void);
	void draw_oil_alarm_screen(void);
	void draw_handbrake_alarm_screen(void);
	
#endif