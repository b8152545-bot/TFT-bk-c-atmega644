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
// pictograms.h — иконки для OLED. Только объявления; определения в pictograms.c

#ifndef _PICTOGRAMS_H_
	#define _PICTOGRAMS_H_

	#include <stdint.h>
	#include <avr/pgmspace.h>

	// ---- Размеры ----
	#define P_width 		  79  
	#define P_height 		  62  
	#define OIL_width		  90
	#define OIL_height 		  32
	#define Wait_width        90
	#define Wait_height       64
	#define Cels_width        3
	#define Cels_height       3
	#define Cels2_width       4
	#define Cels2_height      4
	#define Next_width        11
	#define Next_height       7
	#define Prev_width        11
	#define Prev_height       7
	#define WaterTempL_width  8
	#define WaterTempL_height 15
	#define Road_width        7
	#define Road_height       16
	#define MapS_width        9
	#define MapS_height       8
	#define MapL_width        11
	#define MapL_height       17
	#define Map2L_width       11
	#define Map2L_height      17
	#define MapLDiff_width    11
	#define MapLDiff_height   17
	#define AirTempS_width    6
	#define AirTempS_height   8
	#define AirTempL_width    8
	#define AirTempL_height   16
	#define Angle_width       10
	#define Angle_height      8
	#define Trottle_width     8
	#define Trottle_height    12
	#define IAC_width         8
	#define IAC_height        12
	#define AFC_width         10
	#define AFC_height        15
	#define AFCS_width        9
	#define AFCS_height       14
	#define O2S_width         11
	#define O2S_height        8
	#define O2L_width         3
	#define O2L_height        17
	#define LambdaCorrS_width 11
	#define LambdaCorrS_height 8
	#define LambdaCorrL_width 7
	#define LambdaCorrL_height 15
	#define BatteryS_width    11
	#define BatteryS_height   8
	#define BatteryL_width    3
	#define BatteryL_height   17
	#define FuelTank_width    12
	#define FuelTank_height   15
	#define FuelCanister_width 10
	#define FuelCanister_height 15
	#define OilPressure_width 11
	#define OilPressure_height 17
	#define SPD_width         11
	#define SPD_height        17
	#define InjDuty_width     10
	#define InjDuty_height    15
	#define Temp2_width       9
	#define Temp2_height      15
	#define TempGas_width     10
	#define TempGas_height    15
	#define AirMapIndex_width 11
	#define AirMapIndex_height 11
	#define PistonL_width     7
	#define PistonL_height    16
	#define STOP_width        45
	#define STOP_height       11
	#define READY_width       58
	#define READY_height      11
	#define FAIL_width        46
	#define FAIL_height       11
	#define LETTER_F_width    5
	#define LETTER_F_height   7
	#define LETTER_C_width    5
	#define LETTER_C_height   7
	#define FAN_width         11
	#define FAN_height        17

	// ---- Объявления массивов ----
	extern const uint8_t P_bits[];
	extern const uint8_t OIL_bits[];
	extern const uint8_t Wait_bits[];
	extern const uint8_t Cels_bits[];
	extern const uint8_t Cels2_bits[];
	extern const uint8_t Next_bits[];
	extern const uint8_t Prev_bits[];
	extern const uint8_t WaterTempL_bits[];
	extern const uint8_t Road_bits[];
	extern const uint8_t MapS_bits[];
	extern const uint8_t MapL_bits[];
	extern const uint8_t Map2L_bits[];
	extern const uint8_t MapLDiff_bits[];
	extern const uint8_t AirTempS_bits[];
	extern const uint8_t AirTempL_bits[];
	extern const uint8_t Angle_bits[];
	extern const uint8_t Trottle_bits[];
	extern const uint8_t IAC_bits[];
	extern const uint8_t AFC_bits[];
	extern const uint8_t AFCS_bits[];
	extern const uint8_t O2S_bits[];
	extern const uint8_t O2L_bits[];
	extern const uint8_t LambdaCorrS_bits[];
	extern const uint8_t LambdaCorrL_bits[];
	extern const uint8_t BatteryS_bits[];
	extern const uint8_t BatteryL_bits[];
	extern const uint8_t FuelTank_bits[];
	extern const uint8_t FuelCanister_bits[];
	extern const uint8_t OilPressure_bits[];
	extern const uint8_t SPD_bits[];
	extern const uint8_t InjDuty_bits[];
	extern const uint8_t Temp2_bits[];
	extern const uint8_t TempGas_bits[];
	extern const uint8_t AirMapIndex_bits[];
	extern const uint8_t PistonL_bits[];
	extern const uint8_t STOP_bits[];
	extern const uint8_t READY_bits[];
	extern const uint8_t FAIL_bits[];
	extern const uint8_t LETTER_F_bits[];
	extern const uint8_t LETTER_C_bits[];
	extern const uint8_t FAN_bits[];

	#ifdef NEV_PARSER
		#define Lambda_1_S_width       11
		#define Lambda_1_S_height      8
		#define Lambda_2_S_width       11
		#define Lambda_2_S_height      8
		#define Speed_width            11
		#define Speed_height           17
		#define AfrHit_1_S_width       11
		#define AfrHit_1_S_height      7
		#define AfrHit_2_S_width       11
		#define AfrHit_2_S_height      7
		#define AfrHit_mix_S_width     11
		#define AfrHit_mix_S_height    7
		#define AfrHit_1_L_width       7
		#define AfrHit_1_L_height      14
		#define AfrHit_2_L_width       7
		#define AfrHit_2_L_height      14
		#define AfrHit_mix_L_width     7
		#define AfrHit_mix_L_height    14
		#define Symbol_T_width         3
		#define Symbol_T_height        4
		#define Lambda_L_width         3
		#define Lambda_L_height        17
		#define Lambda_mix_S_width     11
		#define Lambda_mix_S_height    8
		#define Lambda_target_S_width  11
		#define Lambda_target_S_height 8
		#define Symbol_I_width         3
		#define Symbol_I_height        4
		#define Symbol_II_width        3
		#define Symbol_II_height       5
		#define Symbol_mix_width       3
		#define Symbol_mix_height      15

		extern const uint8_t Lambda_1_S_bits[];
		extern const uint8_t Lambda_2_S_bits[];
		extern const uint8_t Speed_bits[];
		extern const uint8_t AfrHit_1_S_bits[];
		extern const uint8_t AfrHit_2_S_bits[];
		extern const uint8_t AfrHit_mix_S_bits[];
		extern const uint8_t AfrHit_1_L_bits[];
		extern const uint8_t AfrHit_2_L_bits[];
		extern const uint8_t AfrHit_mix_L_bits[];
		extern const uint8_t Symbol_T_bits[];
		extern const uint8_t Lambda_L_bits[];
		extern const uint8_t Lambda_mix_S_bits[];
		extern const uint8_t Lambda_target_S_bits[];
		extern const uint8_t Symbol_I_bits[];
		extern const uint8_t Symbol_II_bits[];
		extern const uint8_t Symbol_mix_bits[];
	#endif

#endif