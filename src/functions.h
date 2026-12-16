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
// functions.h — парсер пакетов SECU.

#ifndef _FUNCTIONS_H_
	#define _FUNCTIONS_H_

	#include <stdint.h>

	// Возвращает индекс с учётом размера пакета (NEV_PARSER).
	uint8_t  get_index(uint8_t i);

	// Читает один байт по «эталонному» индексу.
	uint8_t  get_byte(uint8_t i);

	// 16-битные значения из пакета (little-endian).
	int16_t  build_int(uint8_t i);
	uint16_t build_unsigned_int(uint8_t i);

	// Нормированные величины.
	uint16_t get_tps_x10(void);          // TPS в десятых долях % (125 = 12.5 %)
	uint16_t build_speed(uint8_t i);     // скорость в десятых долях км/ч (145 = 14.5 км/ч)

	// Дистанция в метрах с накоплением при сбросе счётчика SECU.
	uint32_t build_distance(uint8_t i);

	// Топливо в мл. Пишет в BK.FuelRide. Вызывается периодически (dt — в мс).
	void     build_fuel(uint16_t dt);

	// Проверка битов CE (обновляет BK.CountCE и BK.StatusCE).
	void     check_ce_errors(void);

	// Сброс суточной статистики: суточный пробег и суточный расход топлива.
	// Обнуляет RAM и сохраняет нули в EEPROM, сохраняя общий одометр.
	void     reset_trip_stats(void);

#endif