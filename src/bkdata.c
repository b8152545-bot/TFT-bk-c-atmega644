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
#include <stdint.h>			// Коротние название int.

#include "bkdata.h"			// Свой заголовок.

// Инициализация структуры
BK_t BK = {
	.DistRide = 0,
	.DistDelta = 0,
	.FuelRide = 0,
	.FuelDelta = 0,
	.DistDay = 0,
	.FuelDay = 0,
	.DistAll = 0,
	.FuelAll = 0,
	.RideTimer = 0,
	.EngineHours = 0,
	.FuelConsumptionRatio = 100,
	.BrightMode = 0,
	.BrightLCD = {0},
	.BrightPWM = {0},
	.ScreenMode = 0,
	.ScreenChange = 0,
	.CountCE = {0},
	.StatusCE = 0,
	.SPEED_CHIME_LIMIT = 80,
	.BrightManualTimer = 0,
	.OilChangeHours = 0,
	.SettingsCursor = 0,
	.HandbrakeAlarm = 0,
};
