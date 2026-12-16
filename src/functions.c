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
#include <avr/eeprom.h>     // eeprom_update_dword (сброс суточной статистики)

#include "functions.h"
#include "uart.h"           // EcuData, DataSize, DataStatus
#include "bkdata.h"         // BK
#include "configuration.h"  // MAX_CE_BITS_COUNT
#include "macros.h"         // CONSTRAIN, BITREAD

// Внутренние статические переменные.
static uint16_t PrevFF_RAW   = 0;     // Предыдущее сырое значение FF форсунки (×256 л/ч).
static uint32_t FF_FracMl    = 0;     // Дробный остаток топлива (мл × 1024) для старой SECU.
static uint32_t PrevDistRaw  = 0;     // Предыдущее сырое значение дистанции от SECU.
static uint32_t PrevFuelRaw  = 0;     // Предыдущее сырое значение топлива от SECU.
static int32_t  DistDeltaAcc = 0;     // Накопленное при сбросах счётчика дистанции.
static int32_t  FuelDeltaAcc = 0;     // Накопленное при сбросах счётчика топлива.
static uint32_t PrevCE       = 0;     // Предыдущее значение битов CE.

// Флаги инициализации "поездки". Вынесены на уровень файла, чтобы их мог
// сбросить reset_trip_stats() — тогда отсчёт поездки начнётся заново.
static uint8_t  DistInit     = 0;     // 1 = точка старта пробега зафиксирована.
static uint8_t  FuelInit     = 0;     // 1 = точка старта расхода зафиксирована.

//=============================================================================
//================================= Индексы ===================================
//=============================================================================

uint8_t get_index(uint8_t i) {
	// Маленький пакет: значения после индекса 27 сдвинуты на -2.
	if (DataSize < 74 && i >= 27) { i -= 2; }
	// Большой пакет: значения после индекса 19 сдвинуты на +1.
	if (DataSize > 105 && i >= 19) { i += 1; }
	return i;
}

uint8_t get_byte(uint8_t i) {
	return EcuData[get_index(i)];
}

//=============================================================================
//========================= 16-битные значения ================================
//=============================================================================

int16_t build_int(uint8_t i) {
	i = get_index(i);

	// Незадействованные параметры SECU отдают 0x7FFF или 0xFFFF → 0.
	if (EcuData[i + 1] == 0xff) {
		if (EcuData[i] == 0x7f || EcuData[i] == 0xff) { return 0; }
	}

	int16_t Value = 0;
	uint8_t *pValue = (uint8_t*)&Value;
	*pValue       = EcuData[i + 1];
	*(pValue + 1) = EcuData[i];
	return Value;
}

uint16_t build_unsigned_int(uint8_t i) {
	i = get_index(i);

	uint16_t Value = 0;
	uint8_t *pValue = (uint8_t*)&Value;
	*pValue       = EcuData[i + 1];
	*(pValue + 1) = EcuData[i];
	return Value;
}

//=============================================================================
//======================= Нормированные величины ==============================
//=============================================================================

uint16_t get_tps_x10(void) {
	// В новых пакетах TPS — 16-битное значение с делителем 64,
	// в старых — 8-битное с делителем 2.
	// Возвращаем десятые доли процента (125 = 12.5 %).
	if (DataSize > 105) {
		return (uint16_t)(((uint32_t)build_unsigned_int(18) * 10UL + 32UL) / 64UL);
	}
	return (uint16_t)get_byte(18) * 5U;
}

uint16_t build_speed(uint8_t i) {
	i = get_index(i);

	uint16_t Value = 0;
	uint8_t* pValue = (uint8_t*)&Value;
	*pValue       = EcuData[i + 1];
	*(pValue + 1) = EcuData[i];

	// Возвращаем скорость в десятых долях км/ч (145 = 14.5 км/ч).
	uint32_t speed_x10 = 0;
	if (DataSize > 91) {
		// Новый формат: скорость уже в км/ч × 32.
		speed_x10 = ((uint32_t)Value * 10UL + 16UL) / 32UL;
	} else {
		// Старый формат: скорость = 11250000000 / (SPEED_SENSOR_COUNT × Value) км/ч.
		if (Value != 0 && Value != 65535) {
			uint32_t num = 11250000000ULL / SPEED_SENSOR_COUNT;   // уже в десятых
			speed_x10 = (num + Value / 2UL) / Value;
		}
	}
	if (speed_x10 > 3330UL) { speed_x10 = 3330UL; }   // CONSTRAIN 0..333 км/ч
	return (uint16_t)speed_x10;
}

//=============================================================================
//============================= Дистанция =====================================
//=============================================================================

uint32_t build_distance(uint8_t i) {
	i = get_index(i);

	// 24-битное значение, little-endian.
	uint32_t Value = 0;
	uint8_t* pValue = (uint8_t*)&Value;
	*pValue       = EcuData[i + 2];
	*(pValue + 1) = EcuData[i + 1];
	*(pValue + 2) = EcuData[i];

	// ВАЖНО: SECU отдаёт дистанцию в КИЛОМЕТРАХ (значение/125) — так же, как в оригинале
	// SECU-3_BK_12864_v2 (Global_Variables.h: DIST в км; порог завершения "DIST > 0.1" = 100 м).
	// Наш проект хранит расстояние в МЕТРАХ (EEPROM, экраны), поэтому переводим в метры.
	uint32_t raw;
	if (DataSize > 91) {
		raw = Value * 8UL;                                    // (Value/125 км) × 1000 = Value×8 м
	} else {
		raw = (uint32_t)Value * 1000UL / SPEED_SENSOR_COUNT;  // ≈ Value/6 м
	}

	// Детекция сброса счётчика SECU: сырое значение уменьшилось.

	if (!DistInit) {
		DistDeltaAcc = -(int32_t)raw; // Обнуляем текущий пробег на старте
		DistInit = 1;
	} else if (raw < PrevDistRaw) {
		DistDeltaAcc += (int32_t)PrevDistRaw;
	}

	PrevDistRaw = raw;

	return (uint32_t)((int32_t)raw + DistDeltaAcc);
}

//=============================================================================
//=============================== Топливо =====================================
//=============================================================================

void build_fuel(uint16_t dt) {
	// Без валидных данных не работаем — не накапливаем нули.
	if (DataStatus != 2) { return; }

	if (DataSize > 91) {
		// Новая SECU: полное значение в пакете.
		uint8_t i = get_index(90);

		uint32_t Value = 0;
		uint8_t* pValue = (uint8_t*)&Value;
		*pValue       = EcuData[i + 2];
		*(pValue + 1) = EcuData[i + 1];
		*(pValue + 2) = EcuData[i];

		// мл = Value × 0.9765625 × ratio × 0.01 = Value × ratio × 5 / 512
		uint32_t prod = (uint32_t)Value * BK.FuelConsumptionRatio;   // ≤ ~2.1e9
		uint32_t raw  = (prod / 512UL) * 5UL + (prod % 512UL) * 5UL / 512UL;

		if (!FuelInit) {
			FuelDeltaAcc = -(int32_t)raw;
			FuelInit = 1;
		} else if (raw < PrevFuelRaw) {
			FuelDeltaAcc += (int32_t)PrevFuelRaw;
		}

		PrevFuelRaw = raw;

		BK.FuelRide = (uint32_t)((int32_t)raw + FuelDeltaAcc);
	} else {
		// Старая SECU: интегрируем мгновенный расход по времени.
		// FF_RAW — сырое значение (×256 л/ч), усредняем соседние и считаем приращение в мл.
		uint16_t curFF = build_unsigned_int(34);
		uint32_t sum   = (uint32_t)PrevFF_RAW + curFF;   // (Prev+Cur), ×256
		// inc(мл) = sum × dt × ratio × 9 / 7372800000 = sum × dt × ratio / 819200000.
		// Дробную часть держим в мл × 1024, чтобы не терять доли при каждом вызове.
		uint64_t num = (uint64_t)sum * dt * BK.FuelConsumptionRatio;
		FF_FracMl += (uint32_t)(num / 800000ULL);        // мл × 1024
		BK.FuelRide += FF_FracMl >> 10;                  // целые мл
		FF_FracMl &= 0x3FF;                              // остаток
		PrevFF_RAW = curFF;
	}
}

//=============================================================================
//=========================== Ошибки CE =======================================
//=============================================================================

void check_ce_errors(void) {
	uint8_t BitsCount = 16;
	if (DataSize >= 74) { BitsCount = MAX_CE_BITS_COUNT; }

	// Собираем 4 байта CE (индексы 23..26) в одно 32-битное число.
	uint32_t CE = 0;
	uint8_t *pValue = (uint8_t *)&CE;
	*pValue       = EcuData[26];
	*(pValue + 1) = EcuData[25];
	*(pValue + 2) = EcuData[24];
	*(pValue + 3) = EcuData[23];

	BK.StatusCE = 0;
	for (uint8_t i = 0; i < BitsCount; i++) {
		// Переход 0 → 1 — новая ошибка, инкрементируем счётчик.
		if (BITREAD(CE, i) && !BITREAD(PrevCE, i)) {
			if (BK.CountCE[i] < 99) { BK.CountCE[i]++; }
		}
		// Текущее количество активных ошибок (бит 15 — служебный, не считаем).
		if (i != 15 && BITREAD(CE, i)) {
			if (BK.StatusCE < 255) { BK.StatusCE++; }
		}
	}
	PrevCE = CE;
}

//=============================================================================
//=================== Сброс суточной статистики ===============================
//=============================================================================

// Полный сброс суточного пробега и суточного расхода топлива.
//
// Второй экран показывает "суточные" как  DistDay (EEPROM) + DistRide (RAM)
// и FuelDay (EEPROM) + FuelRide (RAM), поэтому обнуляем обе части, а также
// переустанавливаем точки старта поездки (флаги DistInit/FuelInit).
//
// ВАЖНО: DistRide/FuelRide общие и для ОБЩЕГО пробега/расхода
// (DistAll + DistRide, FuelAll + FuelRide). Чтобы сброс суточных не "съел"
// общий одометр, текущую поездку сначала сворачиваем в общие счётчики.
void reset_trip_stats(void) {
	// 1. Сворачиваем поездку в общие (накопительные) счётчики.
	BK.DistAll += BK.DistRide;
	BK.FuelAll += BK.FuelRide;

	// 2. Обнуляем суточные накопления и поездку (RAM).
	BK.DistDay  = 0;
	BK.FuelDay  = 0;
	BK.DistRide = 0;
	BK.FuelRide = 0;

	// 3. Сбрасываем точки старта поездки: при следующем пакете от SECU
	//    build_distance()/build_fuel() заново зафиксируют текущее значение
	//    как нулевую отметку, поэтому на экране сразу будут нули.
	DistInit     = 0;
	FuelInit     = 0;
	DistDeltaAcc = 0;
	FuelDeltaAcc = 0;
	PrevDistRaw  = 0;
	PrevFuelRaw  = 0;

	// 4. Сохраняем в EEPROM (адреса — как в eeprom.c):
	//    0  = суточный пробег, 4  = общий пробег,
	//    8  = суточный расход, 12 = общий расход.
	//    eeprom_update_* пишет только при отличии значения (бережёт EEPROM).
	eeprom_update_dword((uint32_t*) 0,  BK.DistDay);   // суточный пробег = 0
	eeprom_update_dword((uint32_t*) 4,  BK.DistAll);   // общий пробег (сохранён)
	eeprom_update_dword((uint32_t*) 8,  BK.FuelDay);   // суточный расход = 0
	eeprom_update_dword((uint32_t*) 12, BK.FuelAll);   // общий расход (сохранён)
}