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
//	Хранение всех необходимых параметров.

#ifndef _BKDATA_H_
	#define _BKDATA_H_

	// Структура для хранения переменных.
	typedef struct BK_t {
		uint32_t DistRide;
		uint32_t DistDelta;
		uint32_t FuelRide;
		uint32_t FuelDelta;
		uint32_t DistDay;
		uint32_t FuelDay;
		uint32_t DistAll;
		uint32_t FuelAll;
		uint16_t RideTimer;
		uint32_t EngineHours;
		uint8_t FuelConsumptionRatio;
		uint8_t BrightMode;
		uint8_t BrightLCD[3];
		uint8_t BrightPWM[3];
		uint8_t ScreenMode;
		int8_t ScreenChange;
		uint8_t CountCE[24];
		uint8_t StatusCE;
		uint8_t FuelTankCalState;
		uint8_t OilPressureCalState;
		uint8_t TimeSetState;
		uint8_t HoursBox;
		uint8_t MinuteBox;
		uint8_t TM1637DataType;
		uint8_t SPEED_CHIME_LIMIT;   // порог срабатывания колокольчика (км/ч)
		uint16_t BrightManualTimer;   // 0 = авто, >0 = ручное управление (мс)
		uint32_t OilChangeHours;   // моточасы до замены масла (в секундах)
		uint8_t  SettingsCursor; // 0=Speed, 1=Bright, 2=Engine, 3=Oil
		uint8_t HandbrakeAlarm;
	} BK_t;
	
	extern struct BK_t BK;		// Делаем структуру внешней.

#endif


/*

BrightMode
	Режим подсветки, 0 - день, 1 - ночь
BrightLCD
	Яркость подсветки дисплея, 0 - день, 1 - ночь, 2 - буфер для перехода
*/