#include <stdint.h>
#include <avr/eeprom.h>     // eeprom_update_dword (сброс суточной статистики)

#include "functions.h"
#include "uart.h"           // EcuData, DataSize, DataStatus
#include "bkdata.h"         // BK
#include "configuration.h"  // MAX_CE_BITS_COUNT
#include "macros.h"         // CONSTRAIN, BITREAD

// Коэффициент для расчёта скорости и дистанции
#define M_PERIOD_DISTANCE (1000.0 / SPEED_SENSOR_COUNT)

// Внутренние статические переменные.
static float    PrevFF_FRQ   = 0.0;   // Предыдущее значение частоты форсунки.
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

float get_tps(void) {
	// В новых пакетах TPS — 16-битное значение с делителем 64,
	// в старых — 8-битное с делителем 2.
	if (DataSize > 105) {
		return (float) build_unsigned_int(18) * 0.015625;
	}
	return (float) get_byte(18) * 0.5;
}

float build_speed(uint8_t i) {
	i = get_index(i);

	uint16_t Value = 0;
	uint8_t* pValue = (uint8_t*)&Value;
	*pValue       = EcuData[i + 1];
	*(pValue + 1) = EcuData[i];

	float Speed = 0.0;
	if (DataSize > 91) {
		// Новый формат: скорость уже в км/ч × 32.
		Speed = (float) Value / 32.0;
	} else {
		// Старый формат: период импульсов ДС, считаем скорость.
		if (Value != 0 && Value != 65535) {
			float Period = (float) Value / 312500.0;
			Speed = ((M_PERIOD_DISTANCE / Period) * 3600.0) * 0.001;
		}
	}
	return CONSTRAIN(Speed, 0.0, 333.0);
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

	float DistTmp;
	// ВАЖНО: SECU отдаёт дистанцию в КИЛОМЕТРАХ (значение/125) — так же, как в оригинале
	// SECU-3_BK_12864_v2 (Global_Variables.h: DIST в км; порог завершения "DIST > 0.1" = 100 м).
	// Наш проект хранит расстояние в МЕТРАХ (EEPROM, экраны), поэтому переводим ×1000.
	if (DataSize > 91) {
		DistTmp = (float) Value / 125.0;   // км
	} else {
		DistTmp = (float) (M_PERIOD_DISTANCE * Value) * 0.001;  // км
	}
	DistTmp *= 1000.0f;   // км → метры

	// Детекция сброса счётчика SECU: сырое значение уменьшилось.
	uint32_t raw = (uint32_t)DistTmp;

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

		float Fuel = (float) Value
		           * 0.9765625
		           * (float) BK.FuelConsumptionRatio
		           * 0.01;

		uint32_t raw = (uint32_t)Fuel;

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
		float FF_FRQ = (float) build_unsigned_int(34) * 0.00390625;
		float FFAVG  = (PrevFF_FRQ + FF_FRQ) * 112.5;   // (3600/16)/2

		float inc = FFAVG
		          * (float) dt / 3600000.0
		          * (float) BK.FuelConsumptionRatio
		          * 0.01;

		BK.FuelRide += (uint32_t) inc;
		PrevFF_FRQ   = FF_FRQ;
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