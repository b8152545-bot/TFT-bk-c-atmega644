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
// Отрисовка блоков данных на экране.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <avr/pgmspace.h>

#include "blocks.h"
#include "bkdata.h"
#include "configuration.h"
#include "fonts.h"
#include "macros.h"
#include "pictograms.h"
#include "oled.h"
#include "uart.h"
#include "functions.h"
#include "buttons.h"
#include "ce_errors.h"
#include "textutils.h"     // ← НОВОЕ
#include "sensors.h"
#include "ds18b20.h"
#include "adc.h"

extern int16_t AlarmBoxTimer;

#define ALARM_ON() (AlarmBoxTimer > 0)

AlarmZone AlarmZones[MAX_ALARM_ZONES];
uint8_t AlarmZoneCount = 0;
void alarm_reset(void) { AlarmZoneCount = 0; }


//=============================================================================
//=========================== Утилиты форматирования ==========================
//=============================================================================


// Правый край ячейки для значения — 40 px от x.
#define CELL_RIGHT(x) ((x) + 40)

// Верх глифа для центрирования в 20-пиксельной ячейке.
#define CELL_TOP(y)   ((y) + ((20 - FontHeight) >> 1))

ColorZone ColorZones[MAX_COLOR_ZONES];
uint8_t ColorZoneCount = 0;

void color_reset(void) { ColorZoneCount = 0; }
void color_box_sized(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color) {
	if (ColorZoneCount < MAX_COLOR_ZONES) {
		ColorZones[ColorZoneCount].x = x;
		ColorZones[ColorZoneCount].y = y;
		ColorZones[ColorZoneCount].w = w;
		ColorZones[ColorZoneCount].h = h;
		ColorZones[ColorZoneCount].color = color;
		ColorZoneCount++;
	}
}

// Инверсия ячейки (выделение аварии).
static void alarm_box_sized(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    if (AlarmZoneCount < MAX_ALARM_ZONES) {
        AlarmZones[AlarmZoneCount].x = x + 1;
        AlarmZones[AlarmZoneCount].y = y + 1;
        AlarmZones[AlarmZoneCount].w = w;
        AlarmZones[AlarmZoneCount].h = h;
        AlarmZoneCount++;
    }
}
#define alarm_box(x, y)     alarm_box_sized((x), (y), 40, 19)   /* F-блок */
#define alarm_box_h(x, y)   alarm_box_sized((x), (y), 40, 9)    /* H-блок */

// Медиана трёх значений.
static int16_t median3(int16_t a, int16_t b, int16_t c) {
    int16_t temp;

    if (a > b) { temp = a; a = b; b = temp; }
    if (b > c) { temp = b; b = c; c = temp; }
    if (a > b) { temp = a; a = b; b = temp; }

    return b;
}

//=============================================================================
//============================== Экраны-агрегаты ==============================
//=============================================================================

void draw_error_box(void) {
	if (BK.StatusCE > 0 && ALARM_ON()) {
		// Регистрируем 4 линии рамки как аварийные зоны
		alarm_box_sized(0, 0, 128, 1);       // верх
		alarm_box_sized(0, 63, 128, 1);      // низ
		alarm_box_sized(0, 1, 1, 62);        // лево
		alarm_box_sized(127, 1, 1, 62);      // право

		oled_draw_frame(0, 0, 128, 64);      // рисуем саму рамку в буфер
		BK.StatusCE = 0;
	}
}

void draw_no_signal(void) {
	oled_set_font(u8g2_font_helvB08_tr);
	const char msg[] = "NO SIGNAL";
	uint8_t w = str_width(msg, 9);
	str_left((128 - w) >> 1, 28, msg, 9);
}

void draw_ce_errors(void) {
	#define ROWS_ON_SCREEN 4
	#define ROW_SPACE_CE   5

	oled_set_font(u8g2_font_helvB08_tr);
	uint8_t H   = FontHeight + ROW_SPACE_CE;
	uint8_t Row = 1;

	for (uint8_t i = 0; i < MAX_CE_BITS_COUNT; i++) {
		if (BK.CountCE[i] > 0) {
			char num[4];
			uint8_t n = fmt_s(num, BK.CountCE[i], 2);

			char item[20];
			strcpy_P(item, (char*)pgm_read_word(&(CEItemsArray[i])));

			// Выводим на строке Row
			uint8_t yt = (Row - 1) * H + 2;
			str_left(1, yt, item, 16);
			str_right(126, yt, num, n);

			Row++;
			if (Row > ROWS_ON_SCREEN) { break; }
		}
	}

	if (Row == 1) {
		const char msg[] = "NO ERRORS";
		uint8_t w = str_width(msg, 9);
		str_left((128 - w) >> 1, 28, msg, 9);
	}
}

// Итоги поездки (как в оригинале SECU-3_BK_12864_v3)
const char TravelTime[]  PROGMEM = "TRAVEL_TIME";
const char TravelDist[]  PROGMEM = "DISTANCE";
const char TravelFuel[]  PROGMEM = "FUEL_CONSUMED";
const char TravelSpeed[] PROGMEM = "AVERAGE_SPEED";

static char StatBuffer[8] = {0};

void draw_statistics(void) {
    #define ROW_SPACE_FINISH 16
    #define ROW_SHIFT 5

    uint8_t Row = 0;
    uint8_t y = 0;

    oled_set_font(u8g2_font_helvB08_tr);

    // Строка 1 - время поездки (минуты)
    Row = 1;

    uint16_t time_int = BK.RideTimer / 60;
    uint8_t time_dec = ((BK.RideTimer % 60) * 10) / 60;

    if (time_int > 999) time_int = 999;

    snprintf(StatBuffer, sizeof(StatBuffer), "%3u.%1u",
             (unsigned)time_int,
             (unsigned)time_dec);

    y = (Row - 1) * ROW_SPACE_FINISH + ROW_SHIFT;
    oled_print_string_f(1, y, TravelTime, 11);
    oled_print_string(100, y, StatBuffer, 5);


    // Строка 2 - пройденное расстояние (км)
    Row = 2;

    uint32_t dist_int = BK.DistRide / 1000;
    uint8_t dist_dec = ((BK.DistRide % 1000) * 10UL) / 1000;

    if (dist_int > 9999) dist_int = 9999;

    snprintf(StatBuffer, sizeof(StatBuffer), "%4lu.%1lu",
             (unsigned long)dist_int,
             (unsigned long)dist_dec);

    y = (Row - 1) * ROW_SPACE_FINISH + ROW_SHIFT;
    oled_print_string_f(1, y, TravelDist, 8);
    oled_print_string(94, y, StatBuffer, 6);


    // Строка 3 - израсходовано топлива (л)
    Row = 3;

    uint32_t fuel_int = BK.FuelRide / 1000;
    uint8_t fuel_dec = ((BK.FuelRide % 1000) * 10UL) / 1000;

    if (fuel_int > 999) fuel_int = 999;

    snprintf(StatBuffer, sizeof(StatBuffer), "%3lu.%1lu",
             (unsigned long)fuel_int,
             (unsigned long)fuel_dec);

    y = (Row - 1) * ROW_SPACE_FINISH + ROW_SHIFT;
    oled_print_string_f(1, y, TravelFuel, 13);
    oled_print_string(100, y, StatBuffer, 5);


    // Строка 4 - средняя скорость (км/ч)
    Row = 4;

    uint32_t SpeedTmp = BK.DistRide * 36UL / 10UL;
    uint16_t rt = BK.RideTimer;

    uint32_t speed_int = rt ? SpeedTmp / rt : 0;
    uint8_t speed_dec = rt ? ((SpeedTmp % rt) * 10UL) / rt : 0;

    if (speed_int > 999) speed_int = 999;
    if (speed_dec > 9) speed_dec = 9;

    snprintf(StatBuffer, sizeof(StatBuffer), "%3lu.%1lu",
             (unsigned long)speed_int,
             (unsigned long)speed_dec);

    y = (Row - 1) * ROW_SPACE_FINISH + ROW_SHIFT;
    oled_print_string_f(1, y, TravelSpeed, 13);
    oled_print_string(100, y, StatBuffer, 5);

    #undef ROW_SPACE_FINISH
    #undef ROW_SHIFT
}
//=============================================================================
//======================== Блоки F (высокие, ~20px) ===========================
//=============================================================================

// Мгновенный расход топлива (F). Левая колонка — иконки F/F или F/C,
// справа — значение (л/ч на стоянке, л/100км в движении).
void draw_ff_fc_f(uint8_t x, uint8_t y) {
	uint16_t spd_x10 = build_speed(29);             // десятые доли км/ч
	uint16_t ff_raw  = build_unsigned_int(34);

	// л/ч × 1000: ff = ff_raw/256 × 0.225 × ratio/100  →  ff_raw × ratio × 9 / 1024
	uint32_t ff_h100 = (uint32_t)ff_raw * BK.FuelConsumptionRatio * 9UL / 1024UL;

	uint8_t mode = (spd_x10 > 30) ? 2 : 1;          // 1 = л/ч (≤3 км/ч), 2 = л/100км
	uint16_t ff_x10;
	if (mode == 2) {
		// л/100км ×10 = (л/ч×1000)×10 / (км/ч×10)
		ff_x10 = (uint16_t)((ff_h100 * 10UL + spd_x10 / 2UL) / spd_x10);
	} else {
		ff_x10 = (uint16_t)((ff_h100 + 50UL) / 100UL);
	}
	if (ff_x10 > 990) { ff_x10 = 990; }             // CONSTRAIN 0..99.0
	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)ff_x10, 4);

	oled_draw_xbmp(x + 2, y + 2, LETTER_F_bits, LETTER_F_width, LETTER_F_height);
	if (mode == 1) {
		oled_draw_xbmp(x + 2, y + 11, LETTER_F_bits, LETTER_F_width, LETTER_F_height);
	} else {
		oled_draw_xbmp(x + 2, y + 11, LETTER_C_bits, LETTER_C_width, LETTER_C_height);
	}

	oled_set_font(u8g2_font_helvB12_tn);
	//str_right(x + 40 - 2, y + 4, buf, n);
	str_right(x + 40, y + 4, buf, n);
}

// Температура ОЖ (F).
void draw_water_temp_f(uint8_t x, uint8_t y) {
	int16_t t_x4 = build_int(7);
	int16_t t    = t_x4 / 4;

	if (t_x4 < WATER_TEMP_MIN * 4 || t_x4 > WATER_TEMP_MAX * 4) {
		alarm_box(x, y);
	}

	oled_draw_xbmp(x + 1, y + 3, WaterTempL_bits, WaterTempL_width, WaterTempL_height);

	char buf[6];
	uint8_t n = fmt_s(buf, t, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 5, y + 4, buf, n);
	oled_draw_xbmp(x + 40 - 4, y + 5, Cels_bits, Cels_width, Cels_height);
}

// Суточный / общий пробег (F, 2 строки).
void draw_distance_f(uint8_t x, uint8_t y) {
	oled_set_font(u8g2_font_haxrcorp4089_tn);
	oled_draw_xbmp(x + 1, y + 2, Road_bits, Road_width, Road_height);

	char buf[10];
	// Строка 1 — суточный пробег, км ×10
	uint32_t day_x10 = ((BK.DistDay + BK.DistRide) * 10UL + 500) / 1000;
	if (day_x10 > 99999) { day_x10 = 99999; }
	uint8_t n = fmt_1dec(buf, (int16_t)day_x10, 5);
	str_right(x + 40 - 1, y + 2, buf, n);

	// Строка 2 — общий пробег, км
	uint32_t all_km = (BK.DistAll + BK.DistRide + 500) / 1000;
	if (all_km > 99999) { all_km = 99999; }
	n = fmt_s(buf, (int16_t)all_km, 5);
	str_right(x + 40 - 1, y + 11, buf, n);
}

// Суточный  пробел (F, 1 строка).
void draw_distance_f_1(uint8_t x, uint8_t y) {
	oled_set_font(u8g2_font_helvB10_tn);
	oled_draw_xbmp(x + 6, y + 2, Road_bits, Road_width, Road_height);

	char buf[10];
	// Строка 1 — суточный пробег, км ×10
	uint32_t day_x10 = ((BK.DistDay + BK.DistRide) * 10UL + 500) / 1000;
	
	// ЗАЩИТА ОТ ПЕРЕПОЛНЕНИЯ int16_t (максимум 32000, чтобы с запасом)
	if (day_x10 > 32000) { day_x10 = 32000; }
	
	uint8_t n = fmt_1dec(buf, (int16_t)day_x10, 5);
	
	str_right(x + 40 + 20, y + 4, buf, n);
}

// ДАД, абсолютное давление (F).
void draw_map_f(uint8_t x, uint8_t y) {
	int16_t map_raw = build_int(3);
	int16_t map_kpa = map_raw / 64;        // ×0.015625 = ÷64

	if (map_kpa > OVERBOOST_LIMIT) {
		alarm_box(x, y);
	}

	oled_draw_xbmp(x + 2, y + 2, MapL_bits, MapL_width, MapL_height);

	char buf[6];
	uint8_t n = fmt_s(buf, map_kpa, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// ДПДЗ (при >1%) или РХХ (на холостых) (F).
void draw_trottle_f(uint8_t x, uint8_t y) {
	uint16_t tps_x10 = get_tps_x10();              // десятые доли %
	char buf[8];
	uint8_t n;

	oled_set_font(u8g2_font_helvB10_tn);

	if (tps_x10 > 10) {                            // > 1.0 %
		n = fmt_1dec(buf, (int16_t)tps_x10, 5);
		oled_draw_xbmp(x + 2, y + 4, Trottle_bits, Trottle_width, Trottle_height);
	} else {
		uint16_t v_x10 = (uint16_t)get_byte(27) * 5U;   // РХХ ×0.5 → десятые
		n = fmt_1dec(buf, (int16_t)v_x10, 5);
		oled_draw_xbmp(x + 1, y + 4, IAC_bits, IAC_width, IAC_height);
	}

	str_right(x + 40 , y + 4, buf, n);
}

// Средний расход топлива суточный / общий (F, 2 строки).
void draw_afc_f(uint8_t x, uint8_t y) {
	uint32_t dist_day = BK.DistDay + BK.DistRide;
	uint32_t dist_all = BK.DistAll + BK.DistRide;
	uint32_t fuel_day = BK.FuelDay + BK.FuelRide;
	uint32_t fuel_all = BK.FuelAll + BK.FuelRide;

	uint32_t afc_x10  = 0;
	uint32_t tafc_x10 = 0;

	if (dist_day > 1000) {
		afc_x10 = (fuel_day * 1000UL) / dist_day;
		if (afc_x10 > 990) { afc_x10 = 990; }
	}
	if (dist_all > 1000) {
		tafc_x10 = (fuel_all * 1000UL) / dist_all;
		if (tafc_x10 > 990) { tafc_x10 = 990; }
	}

	oled_draw_xbmp(x + 3, y + 3, AFC_bits, AFC_width, AFC_height);
	oled_set_font(u8g2_font_haxrcorp4089_tn);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)afc_x10, 4);
	str_right(x + 40 - 1, y + 2, buf, n);

	n = fmt_1dec(buf, (int16_t)tafc_x10, 4);
	str_right(x + 40 - 1, y + 11, buf, n);
}

// Средний расход топлива суточный  (F, 1 строка).
void draw_afc_f_1(uint8_t x, uint8_t y) {
	uint32_t dist_day = BK.DistDay + BK.DistRide;
	uint32_t fuel_day = BK.FuelDay + BK.FuelRide;
	uint32_t afc_x10  = 0;

	if (dist_day > 1000) {
		afc_x10 = (fuel_day * 1000UL) / dist_day;
		if (afc_x10 > 990) { afc_x10 = 990; }
	}


	oled_draw_xbmp(x + 6, y + 3, AFC_bits, AFC_width, AFC_height);
	oled_set_font(u8g2_font_helvB10_tn);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)afc_x10, 4);
	str_right(x + 40 + 20, y + 4, buf, n);

}

// AFR / напряжение УДК, широкий блок (F).
void draw_O2_sensor_f(uint8_t x, uint8_t y, uint8_t Channel) {
	uint8_t bytenum = 62;
	switch (Channel) {
		case 0: bytenum = 62; break;
		case 1: bytenum = 93; break;
		case 2: bytenum = 97; break;
		case 3: bytenum = 99; break;
	}

	int16_t afr_x128 = build_int(bytenum);
	uint8_t lambda_type = 0;

	char buf[8];
	uint8_t n;

	if (afr_x128 > 0 || Channel != 0) {
		lambda_type = 1;
		int32_t afr_x10 = ((int32_t)afr_x128 * 10L) / 128L;
		if (afr_x10 > 999)  { afr_x10 = 999; }
		if (afr_x10 < 0)    { afr_x10 = 0; }
		n = fmt_1dec(buf, (int16_t)afr_x10, 4);
	} else {
		lambda_type = 0;
		int16_t v_x400 = build_int(19);
		int32_t v_x100 = ((int32_t)v_x400 * 100L) / 400L;
		if (v_x100 < 0) { v_x100 = 0; }
		n = fmt_2dec(buf, (int16_t)v_x100, 4);
	}

	if (lambda_type && (afr_x128 < LAMBDA_AFR_MIN || afr_x128 > LAMBDA_AFR_MAX)) {
		alarm_box(x, y);
	}
	
	// Основная иконка — лямбда (тонкая, вертикальная)
	oled_draw_xbmp(x + 2, y + 2, Lambda_L_bits, Lambda_L_width, Lambda_L_height);

	// Маленький маркер канала внизу иконки
	switch (Channel) {
		case 0: oled_draw_xbmp(x + 6, y + 15, Symbol_I_bits, Symbol_I_width, Symbol_I_height); break;
		case 1: oled_draw_xbmp(x + 6, y + 14, Symbol_II_bits, Symbol_II_width, Symbol_II_height); break;
		case 2: oled_draw_xbmp(x + 6, y + 3,  Symbol_mix_bits, Symbol_mix_width, Symbol_mix_height); break;
		case 3: oled_draw_xbmp(x + 6, y + 15, Symbol_T_bits, Symbol_T_width, Symbol_T_height); break;
	}

	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// Напряжение бортсети (F).
/*void draw_battery_f(uint8_t x, uint8_t y) {
	int16_t bat_x400 = build_int(5);
	if (bat_x400 < 0) { bat_x400 = 0; }
	int32_t bat_x10 = ((int32_t)bat_x400 * 10L) / 400L;

	if  (bat_x400 < BATT_VOLT_MIN || bat_x400 > BATT_VOLT_MAX){
		alarm_box(x, y);
	}

	oled_draw_xbmp(x + 2, y + 2, BatteryL_bits, BatteryL_width, BatteryL_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)bat_x10, 4);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}*/

// Напряжение бортсети (F). медианный фильтр
void draw_battery_f(uint8_t x, uint8_t y) {
    // Буфер медианного фильтра.
    static int16_t bat_samples[3];
    static uint8_t bat_index = 0;
    static uint8_t bat_initialized = 0;

    int16_t bat_raw = build_int(5);

    // При первом вызове заполняем буфер первым измерением.
    // Это исключает влияние неинициализированных значений.
    if (!bat_initialized) {
        bat_samples[0] = bat_raw;
        bat_samples[1] = bat_raw;
        bat_samples[2] = bat_raw;
        bat_initialized = 1;
    } else {
        bat_samples[bat_index] = bat_raw;

        bat_index++;
        if (bat_index >= 3) {
            bat_index = 0;
        }
    }

    // Получаем отфильтрованное напряжение.
    int16_t bat_x400 = median3(
        bat_samples[0],
        bat_samples[1],
        bat_samples[2]
    );

    if (bat_x400 < 0) {
        bat_x400 = 0;
    }

    int32_t bat_x10 = ((int32_t)bat_x400 * 10L) / 400L;

    // Проверка аварийного диапазона.
    if (bat_x400 < BATT_VOLT_MIN || bat_x400 > BATT_VOLT_MAX) {
        alarm_box(x, y);
    }

    oled_draw_xbmp(x + 2, y + 2, BatteryL_bits, BatteryL_width, BatteryL_height);

    char buf[8];
    uint8_t n = fmt_1dec(buf, (int16_t)bat_x10, 4);

    oled_set_font(u8g2_font_helvB10_tn);
    str_right(x + 40 - 2, y + 4, buf, n);
}

// Израсходованное топливо за поездку / всего (F, 2 строки).
void draw_fuel_burned_f(uint8_t x, uint8_t y) {
	oled_draw_xbmp(x + 2, y + 3, FuelCanister_bits, FuelCanister_width, FuelCanister_height);
	oled_set_font(u8g2_font_haxrcorp4089_tn);

	char buf[8];
	// Строка 1 — за поездку (л ×10)
	uint32_t day_x10 = (BK.FuelDay + BK.FuelRide + 50) / 100;
	if (day_x10 > 9999) { day_x10 = 9999; }
	uint8_t n = fmt_1dec(buf, (int16_t)day_x10, 4);
	str_right(x + 40 - 1, y + 2, buf, n);

	// Строка 2 — всего (л)
	uint32_t all_l = (BK.FuelAll + BK.FuelRide + 500) / 1000;
	if (all_l > 9999) { all_l = 9999; }
	n = fmt_s(buf, (int16_t)all_l, 4);
	str_right(x + 40 - 1, y + 11, buf, n);
}

// Израсходованное топливо за поездку  (F, 1 строки).
void draw_fuel_burned_f_1(uint8_t x, uint8_t y) {
	oled_draw_xbmp(x + 2, y + 3, FuelCanister_bits, FuelCanister_width, FuelCanister_height);

	char buf[8];
	// Строка 1 — за поездку (л ×10)
	uint32_t day_x10 = (BK.FuelDay + BK.FuelRide + 50) / 100;
	if (day_x10 > 9999) { day_x10 = 9999; }
	uint8_t n = fmt_1dec(buf, (int16_t)day_x10, 4);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 5, y + 4, buf, n);
}

// Обороты двигателя (F).
void draw_rpm_f(uint8_t x, uint8_t y) {
	int16_t rpm = build_int(1);
	if (rpm < 0) { rpm = 0; }
	if (rpm > 9999) { rpm = 9999; }

	if (rpm > RPM_LIMIT) {
		alarm_box(x, y);
	}

	char buf[6];
	uint8_t n = fmt_s(buf, rpm, 4);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// Скорость автомобиля (F).
void draw_speed_f(uint8_t x, uint8_t y) {
	uint16_t spd_x10 = build_speed(29);            // десятые доли км/ч
	uint16_t spd_int = (spd_x10 + 5) / 10;
	if (spd_int > 250) { spd_int = 250; }

	oled_draw_xbmp(x + 2, y + 2, Speed_bits, Speed_width, Speed_height);

	char buf[6];
	uint8_t n = fmt_s(buf, (int16_t)spd_int, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// Скорость автомобиля (F). мед.фильтр
/*void draw_speed_f(uint8_t x, uint8_t y) {
    // Собственный буфер медианного фильтра скорости.
    static int16_t speed_samples[3];
    static uint8_t speed_index = 0;
    static uint8_t speed_initialized = 0;

    // Получаем скорость (в десятых долях км/ч).
    uint16_t spd_x10 = build_speed(29);

    // Ограничиваем диапазон перед преобразованием.
    int16_t spd_raw = (int16_t)((spd_x10 + 5) / 10);
    if (spd_raw > 250) { spd_raw = 250; }

    // Первоначальное заполнение буфера.
    if (!speed_initialized) {
        speed_samples[0] = spd_raw;
        speed_samples[1] = spd_raw;
        speed_samples[2] = spd_raw;
        speed_initialized = 1;
    } else {
        speed_samples[speed_index] = spd_raw;

        speed_index++;
        if (speed_index >= 3) {
            speed_index = 0;
        }
    }

    // Медианная фильтрация.
    int16_t spd_int = median3(
        speed_samples[0],
        speed_samples[1],
        speed_samples[2]
    );

    oled_draw_xbmp(x + 2, y + 2, Speed_bits, Speed_width, Speed_height);

    char buf[6];
    uint8_t n = fmt_s(buf, spd_int, 3);

    oled_set_font(u8g2_font_helvB10_tn);
    str_right(x + 40 - 2, y + 4, buf, n);
}*/

// ШИМ вентилятора охлаждения, % (F).
void draw_fan_pwm_f(uint8_t x, uint8_t y) {
	uint8_t pwm = get_byte(84) / 2;

	oled_draw_xbmp(x + 2, y + 2, FAN_bits, FAN_width, FAN_height);

	char buf[6];
	uint8_t n = fmt_s(buf, pwm, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// Загрузка форсунок, % (F).
void draw_inj_duty_f(uint8_t x, uint8_t y) {
	uint8_t duty = get_byte(81) / 2;

	oled_draw_xbmp(x + 2, y + 3, InjDuty_bits, InjDuty_width, InjDuty_height);

	char buf[6];
	uint8_t n = fmt_s(buf, duty, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 2, y + 4, buf, n);
}

// Уровень топлива (F) — целые литры.
void draw_fuel_tank_level(uint8_t x, uint8_t y) {
	uint16_t fuel = sensors_get_fuel_liters();   // десятые доли литра (415 = 41.5 л)
	if (fuel > 990) { fuel = 990; }              // ограничение ~99.0 л

	if (BK.ScreenMode != 7) {
		// Обычный блок
		oled_draw_xbmp(x + 1, y + 3, FuelTank_bits, FuelTank_width, FuelTank_height);

		if (fuel < (uint16_t)ALARM_FUEL_MIN * 10) {
			alarm_box_sized(x, y, 40, 22);	// высота 22, чтобы закрасить весь блок
		}

		char buf[6];
		uint8_t n = fmt_s(buf, (int16_t)((fuel + 5) / 10), 3);   // округление до целых литров
		oled_set_font(u8g2_font_helvB10_tn);
		str_right(x + 40 - 2, y + 4, buf, n);
	}
}

/* выводим ACP и литры для проверки*/
void draw_debag_fuel(uint8_t x, uint8_t y) {
	uint8_t n;
	char buf[10];
	uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);
	n = fmt_s(buf, (int16_t)adc, 4);
   
	uint16_t fuel = sensors_get_fuel_liters();
	if (fuel > 990) { fuel = 990; }

	oled_set_font(u8g2_font_haxrcorp4089_tn);
	
	str_right(x + 40 - 2, y + 2, buf, n);
	
	uint8_t i = fmt_1dec(buf, (int16_t)fuel, 4);
	str_left(x + 1, y + 12, buf, i);
	
	
}

void draw_debag_oil(uint8_t x, uint8_t y) {
	uint8_t n;
	char buf[10];
	uint16_t adc = read_ADC_avg(ADC_OIL_CHANNEL);
	n = fmt_s(buf, (int16_t)adc, 4);
   
	uint16_t oil = sensors_get_oil_pressure();

	oled_set_font(u8g2_font_haxrcorp4089_tn);
	
	str_right(x + 40 - 2, y + 2, buf, n);
	
	uint8_t i = fmt_1dec(buf, (int16_t)oil, 3);
	str_left(x + 1, y + 12, buf, i);
	
	
}

/*void draw_fuel_tank_level(uint8_t x, uint8_t y) {


	// ВРЕМЕННЫЙ ТЕСТ: Показываем сохранённые напряжения 0л и 40л
	char buf[16];
	oled_set_font(u8g2_font_helvB08_tr);
	
	// Показываем ADC_Tank[0] (должно быть 0 литров)
	uint8_t n0 = fmt_s(buf, (int16_t)ADC_Tank[0], 4);
	str_left(x + 1, y + 2, buf, n0);
	
	// Показываем ADC_Tank[40] (должно быть 40 литров)
	uint8_t n40 = fmt_s(buf, (int16_t)ADC_Tank[40], 4);
	str_left(x + 1, y + 12, buf, n40);
}*/

// Давление масла (F) — ×10 (0.0 ... 9.9 кгс/см²).
void draw_oil_pressure(uint8_t x, uint8_t y) {
	uint16_t oil = sensors_get_oil_pressure();   // десятые доли кгс/см²

	// При RPM < 150 не показываем давление
	int16_t rpm = build_int(1);
	if (rpm < 150) { oil = 0; }

	if (BK.ScreenMode != 8) {
		oled_draw_xbmp(x + 2, y + 2, OilPressure_bits, OilPressure_width, OilPressure_height);

		if (rpm > 600 && oil < 10) {                 // < 1.0 кгс/см²
			alarm_box(x, y);                          // ← только регистрируем зону
		}

		char buf[6];
		uint8_t n = fmt_1dec(buf, (int16_t)oil, 3);
		oled_set_font(u8g2_font_helvB10_tn);
		str_right(x + 40 - 2, y + 4, buf, n);
	}
}

// Салонная температура с DS18B20 (F).
void draw_salon_temp_f(uint8_t x, uint8_t y) {
	if (!ds18b20_is_valid()) {
		// Датчик не отвечает — показываем «--»
		oled_draw_xbmp(x + 2, y + 3, Temp2_bits, Temp2_width, Temp2_height);
		oled_set_font(u8g2_font_helvB10_tn);
		str_right(x + 40 - 5, y + 4, " --", 3);
		return;
	}

	// Температура × 10 из формата × 16: t_x10 = t_x16 * 10 / 16
	int16_t t_x16 = ds18b20_get_temp_x16();
	int32_t t_x10 = ((int32_t)t_x16 * 10L) / 16L;
	if (t_x10 > 999)   { t_x10 = 999; }
	if (t_x10 < -999)  { t_x10 = -999; }

	//oled_draw_xbmp(x + 2, y + 3, Temp2_bits, Temp2_width, Temp2_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)t_x10, 5);
	oled_set_font(u8g2_font_helvB10_tn);
	str_right(x + 40 - 5, y + 4, buf, n);

	// Значок градуса
	oled_draw_xbmp(x + 40 - 4, y + 5, Cels_bits, Cels_width, Cels_height);
}

void draw_angle_f(uint8_t x, uint8_t y) {
	int16_t angle_raw = build_int(9);
	int16_t ddangle_raw = build_int(13);

	// angle_x10 = angle_raw × 5/16
	int32_t angle_x10 = ((int32_t)angle_raw * 5L) / 16L;
	if (angle_x10 > 9999)   { angle_x10 = 9999; }
	if (angle_x10 < -9999)  { angle_x10 = -9999; }

	if (ddangle_raw > 3) {
		alarm_box_h(x, y);
	}

	oled_draw_xbmp(x + 1, y + 2, Angle_bits, Angle_width, Angle_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)angle_x10, 4);
	//oled_set_font(u8g2_font_haxrcorp4089_tn);
	oled_set_font(u8g2_font_helvB10_tn);
	//str_right(x + 40 - , y + 2, buf, n);
	str_right(x + 40 - 2, y + 4, buf, n);
	oled_draw_xbmp(x + 40 - 3, y + 1, Cels_bits, Cels_width, Cels_height);
}
//=============================================================================
//========================== Блоки H (низкие, ~10px) ==========================
//=============================================================================

// AFR / напряжение УДК, малый блок (H).
void draw_O2_sensor_h(uint8_t x, uint8_t y, uint8_t Channel) {
	uint8_t bytenum = 62;
	switch (Channel) {
		case 0: bytenum = 62; break;
		case 1: bytenum = 93; break;
		case 2: bytenum = 97; break;
		case 3: bytenum = 99; break;
	}

	int16_t afr_x128 = build_int(bytenum);
	uint8_t lambda_type = 0;

	char buf[8];
	uint8_t n;

	if (afr_x128 > 0 || Channel != 0) {
		lambda_type = 1;
		int32_t afr_x10 = ((int32_t)afr_x128 * 10L) / 128L;
		if (afr_x10 > 999) { afr_x10 = 999; }
		if (afr_x10 < 0)   { afr_x10 = 0; }
		n = fmt_1dec(buf, (int16_t)afr_x10, 4);
	} else {
		lambda_type = 0;
		int16_t v_x400 = build_int(19);
		int32_t v_x100 = ((int32_t)v_x400 * 100L) / 400L;
		if (v_x100 < 0) { v_x100 = 0; }
		n = fmt_2dec(buf, (int16_t)v_x100, 4);
	}

	if (lambda_type
		&& (afr_x128 < LAMBDA_AFR_MIN || afr_x128 > LAMBDA_AFR_MAX)) {
		alarm_box_h(x, y);
	}

	// Иконка канала
	switch (Channel) {
		case 0: oled_draw_xbmp(x + 2, y + 1, Lambda_1_S_bits, Lambda_1_S_width, Lambda_1_S_height); break;
		case 1: oled_draw_xbmp(x + 2, y + 1, Lambda_2_S_bits, Lambda_2_S_width, Lambda_2_S_height); break;
		case 2: oled_draw_xbmp(x + 2, y + 1, Lambda_mix_S_bits, Lambda_mix_S_width, Lambda_mix_S_height); break;
		case 3: oled_draw_xbmp(x + 2, y + 1, Lambda_target_S_bits, Lambda_target_S_width, Lambda_target_S_height); break;
	}

	oled_set_font(u8g2_font_haxrcorp4089_tn);
	str_right(x + 40 - 5, y + 2, buf, n);
}

// Температура воздуха на впуске (F).
void draw_airtemp_f(uint8_t x, uint8_t y, uint8_t Channel) {
	uint8_t bytenum = (Channel == 1) ? 101 : 36;
	int16_t raw = build_int(bytenum);

	// airtemp_x10 = raw × 10/4 = raw × 5/2
	int32_t t_x10 = ((int32_t)raw * 5L) / 2L;
	
	// Получаем целое значение (отбрасываем десятые)
	int16_t t = (int16_t)(t_x10 / 10);
	if (t > 99)   { t = 99; }
	if (t < -99)  { t = -99; }

	if (raw < AIR_TEMP_MIN || raw > AIR_TEMP_MAX){
		alarm_box(x, y);
	}

	// Иконка (8x16), центрируем по вертикали
	oled_draw_xbmp(x + 1, y + 2, AirTempL_bits, AirTempL_width, AirTempL_height);

	char buf[8];
	// Используем fmt_s для целого числа без запятой (ширина 3: например " -5" или " 25")
	uint8_t n = fmt_s(buf, t, 3);
	oled_set_font(u8g2_font_helvB10_tn);
	
	// Выравниваем текст по правому краю (оставляем 5 px под значок градуса)
	str_right(x + 40 - 5, y + 4, buf, n);
	// Значок градуса
	oled_draw_xbmp(x + 40 - 4, y + 5, Cels_bits, Cels_width, Cels_height);
}

// Лямбда-коррекция (H).
void draw_lambda_corr_h(uint8_t x, uint8_t y, uint8_t Channel) {
	uint8_t bytenum = (Channel == 1) ? 95 : 52;
	int16_t raw = build_int(bytenum);

	// AFR_CORR ×10 = raw × 125 / 64
	int32_t corr_x10 = ((int32_t)raw * 125L) / 64L;
	if (corr_x10 > 9999)   { corr_x10 = 9999; }
	if (corr_x10 < -9999)  { corr_x10 = -9999; }

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)corr_x10, 5);
	if (corr_x10 > 0) { buf[0] = '+'; }   // сдвинем знак вместо пробела

	if (raw < LAMBDA_CORR_MIN || raw > LAMBDA_CORR_MAX) {
		alarm_box_h(x, y);
	}

	oled_draw_xbmp(x + 2, y + 1, LambdaCorrS_bits, LambdaCorrS_width, LambdaCorrS_height);
	oled_set_font(u8g2_font_haxrcorp4089_tn);
	str_right(x + 40 - 5, y + 2, buf, n);
}

// Температура воздуха на впуске (H).
void draw_airtemp_h(uint8_t x, uint8_t y, uint8_t Channel) {
	uint8_t bytenum = (Channel == 1) ? 101 : 36;
	int16_t raw = build_int(bytenum);

	// airtemp_x10 = raw × 10/4 = raw × 5/2
	int32_t t_x10 = ((int32_t)raw * 5L) / 2L;
	if (t_x10 > 9999)   { t_x10 = 9999; }
	if (t_x10 < -9999)  { t_x10 = -9999; }

	if (raw < AIR_TEMP_MIN || raw > AIR_TEMP_MAX) {
		alarm_box_h(x, y);
	}

	oled_draw_xbmp(x + 4, y + 1, AirTempS_bits, AirTempS_width, AirTempS_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)t_x10, 4);
	oled_set_font(u8g2_font_haxrcorp4089_tn);
	str_right(x + 40 - 5, y + 2, buf, n);
	oled_draw_xbmp(x + 40 - 4, y + 2, Cels_bits, Cels_width, Cels_height);
}

// Напряжение бортсети (H).
void draw_battery_h(uint8_t x, uint8_t y) {
	int16_t bat_x400 = build_int(5);
	if (bat_x400 < 0) { bat_x400 = 0; }

	// bat_x10 = bat_x400 / 40
	int16_t bat_x10 = bat_x400 / 40;

	if (bat_x400 < BATT_VOLT_MIN || bat_x400 > BATT_VOLT_MAX) {
		alarm_box_h(x, y);
	}

	oled_draw_xbmp(x + 2, y + 1, BatteryS_bits, BatteryS_width, BatteryS_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, bat_x10, 4);
	oled_set_font(u8g2_font_haxrcorp4089_tn);
	str_right(x + 40 - 5, y + 2, buf, n);
}

// Угол опережения зажигания (H).
void draw_angle_h(uint8_t x, uint8_t y) {
	int16_t angle_raw = build_int(9);
	int16_t ddangle_raw = build_int(13);

	// angle_x10 = angle_raw × 5/16
	int32_t angle_x10 = ((int32_t)angle_raw * 5L) / 16L;
	if (angle_x10 > 9999)   { angle_x10 = 9999; }
	if (angle_x10 < -9999)  { angle_x10 = -9999; }

	if (ddangle_raw > 3) {
		alarm_box_h(x, y);
	}

	oled_draw_xbmp(x + 2, y + 1, Angle_bits, Angle_width, Angle_height);

	char buf[8];
	uint8_t n = fmt_1dec(buf, (int16_t)angle_x10, 4);
	oled_set_font(u8g2_font_haxrcorp4089_tn);
	str_right(x + 40 - 5, y + 2, buf, n);
	oled_draw_xbmp(x + 40 - 4, y + 2, Cels_bits, Cels_width, Cels_height);
}

