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
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>      // wdt_reset() в циклах записи EEPROM

#include "sensors.h"
#include "configuration.h"
#include "adc.h"
#include "pinout.h"
#include "functions.h" // для build_speed


// Определения таблиц — СЫРЫЕ значения АЦП (0..1023), uint16_t.
uint16_t ADC_Tank[TANK_CAL_POINTS];
uint16_t ADC_Oil[OIL_CAL_POINTS];

//---------------------------------------------------------
// Дефолтные линейные таблицы — на случай чистого EEPROM.
// Записываются один раз, потом пользователь калибрует вручную.
//---------------------------------------------------------
void sensors_init_defaults(void) {
	// Линейные «заглушки» в сырых отсчётах АЦП — на случай пустого EEPROM.
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		ADC_Tank[i] = (uint16_t)((uint32_t)i * 827U / (TANK_CAL_POINTS - 1));   // 0 → 827
	}
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		ADC_Oil[i] = (uint16_t)((uint32_t)i * 868U / (OIL_CAL_POINTS - 1));     // 0 → 868
	}
}

//---------------------------------------------------------
// Целочисленная интерполяция: сырой АЦП -> значение в десятых долях.
// Таблица — СЫРЫЕ значения АЦП (uint16_t), монотонная (возр. или убыв.).
// Каждая точка таблицы = целый шаг (1 л / 1 кгс/см²), поэтому результат
// возвращаем в десятых долях (например 415 = 41.5 л).
// Защита от немонотонности и от нулевых дельт.
//---------------------------------------------------------
static uint16_t interp(const uint16_t* table, uint8_t points, uint16_t adc) {
	uint8_t is_increasing = (table[points - 1] > table[0]);

	// Жёстко ограничиваем вход рамками калибровки!
	if (is_increasing) {
		if (adc < table[0])          { adc = table[0]; }
		if (adc > table[points - 1]) { adc = table[points - 1]; }
	} else {
		if (adc > table[0])          { adc = table[0]; }
		if (adc < table[points - 1]) { adc = table[points - 1]; }
	}

	for (uint8_t i = 1; i < points; i++) {
		int32_t dx = (int32_t)table[i] - (int32_t)table[i - 1];
		if (dx == 0) { continue; }   // нулевая дельта — точку пропускаем

		int32_t x0 = (int32_t)table[i - 1];
		int32_t x1 = (int32_t)table[i];
		int32_t lo = (x0 < x1) ? x0 : x1;
		int32_t hi = (x0 < x1) ? x1 : x0;

		// Точные границы включаем (>= и <=).
		if ((int32_t)adc >= lo && (int32_t)adc <= hi) {
			// y = (i-1) + (adc - x0) / dx;  затем умножаем на 10 (десятые доли).
			int32_t result = (int32_t)(i - 1) * 10 + ((int32_t)adc - x0) * 10 / dx;
			if (result < 0) { result = 0; }
			return (uint16_t)result;
		}
	}
	return 0;
}

uint16_t sensors_get_fuel_liters(void) {
    uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);
    uint16_t raw_fuel;

    // 1. Получаем "сырое" значение.
    // Таблица бака убывающая (пустой бак — высокий АЦП, полный — низкий),
    // поэтому ниже точки 40 л трактуем как полный бак (41 л).
    if (adc >= FUEL_ADC_MIN && adc <= ADC_Tank[TANK_CAL_POINTS - 1]) {
        raw_fuel = 410;              // 41.0 л
    } else {
        raw_fuel = interp(ADC_Tank, TANK_CAL_POINTS, adc);
    }

    // 2. МЕДИАННЫЙ ФИЛЬТР (массив из 5 значений)
    #define FILTER_SIZE 5
    static uint16_t fuel_buffer[FILTER_SIZE] = {0};
    static uint8_t buf_index = 0;
    static uint8_t is_ready = 0;

    // Кладем новое значение в кольцевой буфер
    fuel_buffer[buf_index] = raw_fuel;
    buf_index++;
    if (buf_index >= FILTER_SIZE) {
        buf_index = 0;
        is_ready = 1; // Ждем, пока наберется 5 значений при старте
    }

    // Пока массив не заполнился, выдаем сырое значение
    if (!is_ready) return raw_fuel;

    // Копируем массив для сортировки (чтобы не испортить оригинал)
    uint16_t temp[FILTER_SIZE];
    for (uint8_t i = 0; i < FILTER_SIZE; i++) {
        temp[i] = fuel_buffer[i];
    }

    // Сортировка пузырьком (для 5 элементов работает моментально)
    for (uint8_t i = 0; i < FILTER_SIZE - 1; i++) {
        for (uint8_t j = 0; j < FILTER_SIZE - i - 1; j++) {
            if (temp[j] > temp[j + 1]) {
                uint16_t swap = temp[j];
                temp[j] = temp[j + 1];
                temp[j + 1] = swap;
            }
        }
    }

    // Возвращаем медиану (серединное значение)
    return temp[FILTER_SIZE / 2]; 
}

uint16_t sensors_get_oil_pressure(void) {
	uint16_t adc = read_ADC_avg(ADC_OIL_CHANNEL);
	uint16_t current_oil = interp(ADC_Oil, OIL_CAL_POINTS, adc);
    
    static uint16_t smoothed = 0;
    static uint8_t  oil_ready = 0;
    
 
    // Первое значение берём как есть (без "разгона" от нуля).
    if (!oil_ready) { smoothed = current_oil; oil_ready = 1; return smoothed; }

    int32_t d = (int32_t)current_oil - (int32_t)smoothed;

#if (OIL_FILTER_SNAP > 0)
    // Резкий скачок (газ/сброс) — откликаемся мгновенно, без задержки.
    if (d >= OIL_FILTER_SNAP || d <= -OIL_FILTER_SNAP) { smoothed = current_oil; return smoothed; }
#endif

    // Иначе — быстрый рост (K_UP) и мягкий спад (K_DOWN), с округлением.
    int32_t ad = (d >= 0) ? d : -d;
    int32_t k  = (d >= 0) ? OIL_FILTER_K_UP : OIL_FILTER_K_DOWN;
    if (k < 1) { k = 1; }
    int32_t step = (ad + k / 2) / k;
    smoothed = (uint16_t)((d >= 0) ? ((int32_t)smoothed + step)
                                   : ((int32_t)smoothed - step));


	return smoothed;
}

//---------------------------------------------------------
// Сохранение калибровок в EEPROM (адреса — из configuration.h)
//---------------------------------------------------------
void sensors_save_tank(void) {
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		eeprom_update_word((uint16_t*)(uintptr_t)(EEPROM_TANK_ADDR + i * sizeof(uint16_t)), ADC_Tank[i]);
		wdt_reset();
	}
}

// Восстановить тарировку бака из EEPROM (нужно при отмене калибровки,
// т.к. калибровка пишет прямо в рабочую таблицу ADC_Tank[]).
void sensors_load_tank(void) {
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		ADC_Tank[i] = eeprom_read_word((const uint16_t*)(uintptr_t)(EEPROM_TANK_ADDR + i * sizeof(uint16_t)));
	}
}

#ifdef SAVE_EEPROM_FUEL

    //=========================================================
	//======== ЗАПИСЬ В EEPROM ================================
	//=========================================================

	// Тарировочная таблица датчика топлива (сырой АЦП, 0..1023).
	const uint16_t TankCalibration[TANK_CAL_POINTS] PROGMEM = {
		762,  //  0 л
		753,  //  1 л
		745,  //  2 л
		724,  //  3 л
		712,  //  4 л
		701,  //  5 л
		691,  //  6 л
		687,  //  7 л
		677,  //  8 л
		664,  //  9 л
		649,  // 10 л
		635,  // 11 л
		627,  // 12 л
		624,  // 13 л
		616,  // 14 л
		605,  // 15 л
		592,  // 16 л
		581,  // 17 л
		577,  // 18 л
		565,  // 19 л
		551,  // 20 л
		537,  // 21 л
		521,  // 22 л
		504,  // 23 л
		492,  // 24 л
		479,  // 25 л
		466,  // 26 л
		452,  // 27 л
		437,  // 28 л
		421,  // 29 л
		405,  // 30 л
		388,  // 31 л
		370,  // 32 л
		352,  // 33 л
		331,  // 34 л
		311,  // 35 л
		289,  // 36 л
		268,  // 37 л
		244,  // 38 л
		219,  // 39 л
		169   // 40 л
	};

	//---------------------------------------------------------
	// Запись тарировочной таблицы топлива в EEPROM
	//---------------------------------------------------------
	void array_save_tank(void)
	{
		for (uint8_t i = 0; i < TANK_CAL_POINTS; i++)
		{
			uint16_t value = pgm_read_word(&TankCalibration[i]);

			// Обновляем оперативную копию (чтобы сразу заработало без перезагрузки)
			ADC_Tank[i] = value;

			// Записываем в EEPROM (2 байта на точку)
			eeprom_update_word(
				(uint16_t*)(uintptr_t)(EEPROM_TANK_ADDR + i * sizeof(uint16_t)),
				value
			);
			wdt_reset();
		}
	}

#endif


void sensors_save_oil(void) {
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		eeprom_update_word((uint16_t*)(uintptr_t)(EEPROM_OIL_ADDR + i * sizeof(uint16_t)), ADC_Oil[i]);
		wdt_reset();
	}
}

// Восстановить тарировку масла из EEPROM (отмена калибровки).
void sensors_load_oil(void) {
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		ADC_Oil[i] = eeprom_read_word((const uint16_t*)(uintptr_t)(EEPROM_OIL_ADDR + i * sizeof(uint16_t)));
	}
}

#ifdef SAVE_EEPROM_OIL

    //=========================================================
	//======== ЗАПИСЬ В EEPROM ================================
	//=========================================================

	// Тарировочная таблица датчика масла (сырой АЦП, 0..1023).
	// Значения сняты на авто (0...6 кгс/см²).
	const uint16_t OilCalibration[OIL_CAL_POINTS] PROGMEM = {
		687,  //  0 кгс/см²
		670,  //  1 кгс/см²
		633,  //  2 кгс/см²
		586,  //  3 кгс/см²
		510,  //  4 кгс/см²
		451,  //  5 кгс/см²
		413   //  6 кгс/см²
	};

	//---------------------------------------------------------
	// Запись тарировочной таблицы масла в EEPROM
	//---------------------------------------------------------
	void array_save_oil(void)
	{
		for (uint8_t i = 0; i < OIL_CAL_POINTS; i++)
		{
			uint16_t value = pgm_read_word(&OilCalibration[i]);

			// Обновляем оперативную копию
			ADC_Oil[i] = value;

			// Записываем в EEPROM (2 байта на точку)
			eeprom_update_word(
				(uint16_t*)(uintptr_t)(EEPROM_OIL_ADDR + i * sizeof(uint16_t)),
				value
			);
			wdt_reset();
		}
	}

#endif