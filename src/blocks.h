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
// Блоки данных для экрана.

#ifndef _BLOCKS_H_
	#define _BLOCKS_H_

	#include <stdint.h>

	#define MAX_ALARM_ZONES 12

	typedef struct {
		uint8_t x, y, w, h;
	} AlarmZone;

	extern AlarmZone AlarmZones[MAX_ALARM_ZONES];
	extern uint8_t AlarmZoneCount;
	extern uint8_t AlarmFlashState;

	void alarm_reset(void);
	
	// Экраны-агрегаты.
	void draw_statistics(void);
	void draw_ce_errors(void);
	void draw_error_box(void);
	void draw_no_signal(void);

	// Блоки данных.
	void draw_ff_fc_f(uint8_t x, uint8_t y);
	void draw_water_temp_f(uint8_t x, uint8_t y);
	void draw_distance_f(uint8_t x, uint8_t y);
	void draw_distance_f_1(uint8_t x, uint8_t y);
	void draw_map_f(uint8_t x, uint8_t y);
	void draw_trottle_f(uint8_t x, uint8_t y);
	void draw_afc_f(uint8_t x, uint8_t y);
	void draw_afc_f_1(uint8_t x, uint8_t y);
	void draw_airtemp_f(uint8_t x, uint8_t y, uint8_t Channel);
	void draw_O2_sensor_h(uint8_t x, uint8_t y, uint8_t Channel);
	void draw_O2_sensor_f(uint8_t x, uint8_t y, uint8_t Channel);
	void draw_lambda_corr_h(uint8_t x, uint8_t y, uint8_t Channel);
	void draw_airtemp_h(uint8_t x, uint8_t y, uint8_t Channel);
	void draw_battery_h(uint8_t x, uint8_t y);
	void draw_battery_f(uint8_t x, uint8_t y);
	void draw_fuel_burned_f(uint8_t x, uint8_t y);
	void draw_fuel_burned_f_1(uint8_t x, uint8_t y);
	void draw_rpm_f(uint8_t x, uint8_t y);
	void draw_speed_f(uint8_t x, uint8_t y);
	void draw_angle_h(uint8_t x, uint8_t y);
	void draw_fan_pwm_f(uint8_t x, uint8_t y);
	void draw_inj_duty_f(uint8_t x, uint8_t y);
	void draw_fuel_tank_level(uint8_t x, uint8_t y);
	void draw_oil_pressure(uint8_t x, uint8_t y);
	void draw_salon_temp_f(uint8_t x, uint8_t y);
	void draw_angle_f(uint8_t x, uint8_t y);
	void draw_debag_fuel(uint8_t x, uint8_t y);
	void draw_debag_oil(uint8_t x, uint8_t y);

		// ---- Цветные зоны (для курсора, выделений и т.п.) ----
	#define MAX_COLOR_ZONES 4

	typedef struct {
		uint8_t  x, y, w, h;
		uint16_t color;   // RGB565
	} ColorZone;

	extern ColorZone ColorZones[MAX_COLOR_ZONES];
	extern uint8_t ColorZoneCount;

	void color_reset(void);
	void color_box_sized(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color);
	#define color_box(x, y, w, h, color)  color_box_sized((x), (y), (w), (h), (color))

#endif