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
#include <avr/eeprom.h>

#include "eeprom.h"			// Свой заголовок.
#include "bkdata.h"			// Структура с данными.
#include "configuration.h"	// Настройки.
#include "sensors.h"
#include "configuration.h"

// Чтение EEPROM
void read_eeprom() {
	// Пробег в метрах, расход топлива в мл.
    
	BK.DistDay = eeprom_read_dword((uint32_t*) 0);		// Пробег суточный (0-3).
	BK.DistAll = eeprom_read_dword((uint32_t*) 4);		// Пробег общий (4-7).
	BK.FuelDay = eeprom_read_dword((uint32_t*) 8);		// Топливо суточный (8-11).
	BK.FuelAll = eeprom_read_dword((uint32_t*) 12);	// Топливо всего (12-15).
	BK.EngineHours = eeprom_read_dword((uint32_t*) 16);	// Моточасы (16-19).

    // Подсветка OLED
	BK.BrightLCD[0] = eeprom_read_byte((uint8_t*) 20);
	BK.BrightLCD[1] = eeprom_read_byte((uint8_t*) 21);

	if (BK.BrightLCD[0] <= BK.BrightLCD[1] ||
		(BK.BrightLCD[0] - BK.BrightLCD[1]) < 20 ||
		BK.BrightLCD[0] > 255) {
		BK.BrightLCD[0] = 240;   // верхний: чуть ниже 255, чтобы не залипало
		BK.BrightLCD[1] = 40;    // нижний
		eeprom_update_byte((uint8_t*) 20, BK.BrightLCD[0]);
		eeprom_update_byte((uint8_t*) 21, BK.BrightLCD[1]);
	}

	// Защита от мусора (чистый EEPROM = 0xFF = оба порога равны 255 → span = 0 → деление на ноль)
	if (BK.BrightLCD[0] <= BK.BrightLCD[1] || BK.BrightLCD[0] > 255) {
		BK.BrightLCD[0] = 255;   // верхний порог = максимум
		BK.BrightLCD[1] = 30;    // нижний порог = минимум
		eeprom_update_byte((uint8_t*) 20, BK.BrightLCD[0]);
		eeprom_update_byte((uint8_t*) 21, BK.BrightLCD[1]);
	}

	// Подсветка ШИМ
	BK.BrightPWM[0] = eeprom_read_byte((uint8_t*) 22);
	BK.BrightPWM[1] = eeprom_read_byte((uint8_t*) 23);

	// Коэффициент коррекции расхода топлива
	BK.FuelConsumptionRatio = eeprom_read_byte((uint8_t*) 24);
	if (BK.FuelConsumptionRatio > 125 || BK.FuelConsumptionRatio < 75) {
		BK.FuelConsumptionRatio = 100;
	}

		// ---- Калибровка бака (сырой АЦП, uint16_t) ----
	uint8_t tank_zero = 1;
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		eeprom_read_block(&ADC_Tank[i], (const void*)(EEPROM_TANK_ADDR + i * sizeof(uint16_t)), sizeof(uint16_t));
		if (ADC_Tank[i] > 0 && ADC_Tank[i] <= 1023) { tank_zero = 0; }
	}

	// ---- Калибровка масла (сырой АЦП, uint16_t) ----
	uint8_t oil_zero = 1;
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		eeprom_read_block(&ADC_Oil[i], (const void*)(EEPROM_OIL_ADDR + i * sizeof(uint16_t)), sizeof(uint16_t));
		if (ADC_Oil[i] > 0 && ADC_Oil[i] <= 1023) { oil_zero = 0; }
	}

	// Если EEPROM был пуст — ставим линейный дефолт и записываем
	if (tank_zero) {
		sensors_init_defaults();
		sensors_save_tank();
	}
	if (oil_zero) {
		// масло инициализируется в sensors_init_defaults — но нужно, если бак не был пуст
		// поэтому забиваем масло тоже:
		for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
			ADC_Oil[i] = (uint16_t)((uint32_t)i * 868U / (OIL_CAL_POINTS - 1));
		}
		sensors_save_oil();
	}
		BK.SPEED_CHIME_LIMIT = eeprom_read_byte((const uint8_t*)EEPROM_SPEED_LIMIT_ADDR);
	// Если EEPROM пуст (0xFF) или мусор — ставим 80 по умолчанию
	if (BK.SPEED_CHIME_LIMIT == 0xFF || BK.SPEED_CHIME_LIMIT < 10) {
		BK.SPEED_CHIME_LIMIT = 80;
	}
		BK.TM1637DataType = eeprom_read_byte((const uint8_t*)EEPROM_TM1637_TYPE_ADDR);
	if (BK.TM1637DataType > 8) {       // 0xFF (чистый EEPROM) или мусор
		BK.TM1637DataType = 0;
	}

	BK.OilChangeHours = eeprom_read_dword((uint32_t*)EEPROM_OIL_CHANGE_ADDR);   // моточасы масла (123-126), в секундах

	// Защита от мусора/старых данных (было uint16 → стало uint32).
	// Больше ~100000 часов — очевидно битое значение, обнуляем.
	if (BK.OilChangeHours > ((uint32_t)100000 * 3600UL)) {
		BK.OilChangeHours = 0;
	}
}

// Запись EEPROM
void update_eeprom(uint8_t OverWrite) {
	uint32_t DstDay = BK.DistDay + BK.DistRide;
	uint32_t DstAll = BK.DistAll + BK.DistRide;

	uint32_t Fuel = BK.FuelDay + BK.FuelRide;
	uint32_t FuelAll = BK.FuelAll + BK.FuelRide;

	if (OverWrite) {
		#ifdef WRITE_DISTANCE_DAY
			DstDay = WRITE_DISTANCE_DAY;
		#endif
		#ifdef WRITE_DISTANCE_ALL
			DstAll = WRITE_DISTANCE_ALL;
		#endif
		#ifdef WRITE_FUEL_BURNED_DAY
			Fuel = WRITE_FUEL_BURNED_DAY;
		#endif
		#ifdef WRITE_FUEL_BURNED_ALL
			FuelAll = WRITE_FUEL_BURNED_ALL;
		#endif
		#ifdef WRITE_ENGINE_HOURS
			BK.EngineHours = WRITE_ENGINE_HOURS;	
		#endif
		#ifdef WRITE_BRIGHT_LCD_NIGHT
			BK.BrightLCD[1] = WRITE_BRIGHT_LCD_NIGHT;
		#endif
		#ifdef WRITE_BRIGHT_LCD_DAY
			BK.BrightLCD[0] = WRITE_BRIGHT_LCD_DAY;		
		#endif
		#ifdef WRITE_BRIGHT_PWM_NIGHT
			BK.BrightPWM[1] = WRITE_BRIGHT_PWM_NIGHT;
		#endif
		#ifdef WRITE_BRIGHT_PWM_DAY
			BK.BrightPWM[0] = WRITE_BRIGHT_PWM_DAY;
		#endif
	}

    // Пробег суточный
    eeprom_update_dword((uint32_t*) 0, DstDay); // 0-3
    //  Пробег общий
    eeprom_update_dword((uint32_t*) 4, DstAll); // 4-7
    // Топливо суточный
    eeprom_update_dword((uint32_t*) 8, Fuel); // 8-11
    // Топливо всего
    eeprom_update_dword((uint32_t*) 12, FuelAll); // 12-15
    // Моточасы
    eeprom_update_dword((uint32_t*) 16, BK.EngineHours); // 16-19

    // Подсветка OLED
    eeprom_write_byte((uint8_t*) 20, BK.BrightLCD[0]);
    eeprom_write_byte((uint8_t*) 21, BK.BrightLCD[1]);
    // Подсветкой ШИМ
    eeprom_write_byte((uint8_t*) 22, BK.BrightPWM[0]);
    eeprom_write_byte((uint8_t*) 23, BK.BrightPWM[1]);

	// Коэффициент коррекции расхода топлива
	eeprom_write_byte((uint8_t*) 24, BK.FuelConsumptionRatio);
	eeprom_update_byte((uint8_t*)EEPROM_SPEED_LIMIT_ADDR, BK.SPEED_CHIME_LIMIT);
	eeprom_update_byte((uint8_t*)EEPROM_TM1637_TYPE_ADDR, BK.TM1637DataType);
	eeprom_update_dword((uint32_t*)EEPROM_OIL_CHANGE_ADDR, BK.OilChangeHours); // моточасы масла 123-126
}