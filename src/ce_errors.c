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
// ce_errors.c
#include <avr/pgmspace.h>
#include "ce_errors.h"

//=============================================================================
//================================= Ошибки CE =================================
//=============================================================================
const char CEItem_0[] PROGMEM =  "CKPS_FAIL       ";
const char CEItem_1[] PROGMEM =  "EEPROM_PR_BROKEN";
const char CEItem_2[] PROGMEM =  "PROGRAM_BROKEN  ";
const char CEItem_3[] PROGMEM =  "KSP_CHIP_FAILED ";
const char CEItem_4[] PROGMEM =  "KNOCK_DETECTED  ";
const char CEItem_5[] PROGMEM =  "MAP_SENSOR_FAIL ";
const char CEItem_6[] PROGMEM =  "TEMP_SENSOR_FAIL";
const char CEItem_7[] PROGMEM =  "VOLT_SENSOR_FAIL";
const char CEItem_8[] PROGMEM =  "DWELL_CONTROL   ";
const char CEItem_9[] PROGMEM =  "CAMS_FAIL       ";
const char CEItem_10[] PROGMEM = "TPS_SENSOR_FAIL ";
const char CEItem_11[] PROGMEM = "ADD_I1_SENSOR   ";
const char CEItem_12[] PROGMEM = "ADD_I2_SENSOR   ";
const char CEItem_13[] PROGMEM = "ADD_I3_SENSOR   ";
const char CEItem_14[] PROGMEM = "ADD_I4_SENSOR   ";
const char CEItem_15[] PROGMEM = "SYS_START       ";
const char CEItem_16[] PROGMEM = "ADD_I5_SENSOR   ";
const char CEItem_17[] PROGMEM = "ADD_I6_SENSOR   ";
const char CEItem_18[] PROGMEM = "ADD_I7_SENSOR   ";
const char CEItem_19[] PROGMEM = "ADD_I8_SENSOR   ";
const char CEItem_20[] PROGMEM = "OIL_LOW_PRESSURE";
const char CEItem_21[] PROGMEM = "EEPROM_BROKEN   ";
const char CEItem_22[] PROGMEM = "INJECTOR_LIMIT  ";
const char CEItem_23[] PROGMEM = "LTFT_TBL_BROKEN ";

const char* const CEItemsArray[] PROGMEM = {CEItem_0, CEItem_1
  , CEItem_2, CEItem_3, CEItem_4, CEItem_5, CEItem_6, CEItem_7
  , CEItem_8, CEItem_9, CEItem_10, CEItem_11, CEItem_12
  , CEItem_13, CEItem_14, CEItem_15, CEItem_16, CEItem_17, CEItem_18
  , CEItem_19, CEItem_20, CEItem_21, CEItem_22, CEItem_23};