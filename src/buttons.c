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
#include <stdint.h>				// Коротние название int.
#include <avr/io.h>				// Названия регистров и номера бит.

#include "buttons.h"			// Свой заголовок.
#include "macros.h"				// Макросы.
#include "pinout.h"				// Начначение выводов контроллера.
#include "bkdata.h"				// Структура с данными.
#include "configuration.h"		// Настройки.
#include "sensors.h"
#include "adc.h"
#include "configuration.h"
#include "rtc.h"
#include <avr/eeprom.h>
#include "power.h"
#include "functions.h"			// reset_trip_stats()


/*
	Состояние кнопок:
		0 - не нажата,
		1..99 - ожидание после нажатия,
		100 - событие обработано,
		101..149 - откат после срабатывания,
		201 - короткое нажатие,
		202 - длинное нажатие.
*/
uint8_t ButtonState[4] = {};	//Ввер/внизх, вправо/влево

// Прототипы функций.
static void button_read(uint8_t State, uint8_t N);

void buttons_init() {
	// Настраиваем выводы для кнопок/энкодера.
	SET_PIN_MODE_INPUT(BUTTON_UP_PIN);
	SET_PIN_HIGH(BUTTON_UP_PIN);
	SET_PIN_MODE_INPUT(BUTTON_DOWN_PIN);
	SET_PIN_HIGH(BUTTON_DOWN_PIN);
	SET_PIN_MODE_INPUT(BUTTON_RIGHT_PIN);
	SET_PIN_HIGH(BUTTON_RIGHT_PIN);
	#ifndef ENCODER_CONTROL
		SET_PIN_MODE_INPUT(BUTTON_LEFT_PIN);
		SET_PIN_HIGH(BUTTON_LEFT_PIN);
	#endif
}

void button_action(void) {
	// Навигация между экранами — только если не в калибровке.
	// Экраны 6 (меню), 7 (бак) и 8 (масло) — модальные: у них своя обработка кнопок.
	uint8_t cal_active = (BK.FuelTankCalState || BK.OilPressureCalState || BK.TimeSetState ||
	                      (BK.ScreenMode == 6) || (BK.ScreenMode == 7) || (BK.ScreenMode == 8));
	if (!cal_active) {
		// RIGHT — вперёд, с wrap
		if (ButtonState[2] == 201) {        // индекс 2 = RIGHT
			BK.ScreenChange = 1;
			BK.ScreenMode = (BK.ScreenMode >= 8) ? 0 : (BK.ScreenMode + 1);
			ButtonState[2] = 100;
		}
		// LEFT — назад, БЕЗ wrap (как в старом коде)
		if (ButtonState[3] == 201) {        // индекс 3 = LEFT
			if (BK.ScreenMode > 0) {         // ← проверка ПЕРЕД изменением
				BK.ScreenChange = -1;
				BK.ScreenMode--;
			}
			ButtonState[3] = 100;            // событие всегда поглощаем
		}
	}

	switch (BK.ScreenMode) {
		case 0: break;
		case 1: {  // Второй экран: сброс суточного пробега и расхода (длинный UP)
			if (ButtonState[0] == 202) {
				// Есть что сбрасывать? (суточное = база из EEPROM + поездка)
				if ((BK.DistDay + BK.DistRide) > 0 ||
					(BK.FuelDay + BK.FuelRide) > 0) {
					reset_trip_stats();
					beep_short();            // звуковое подтверждение сброса
				}
				ButtonState[0] = 100;        // поглощаем событие, пока кнопка зажата
			}
		}
			break;
		case 2: {  // acceleration — настройка FuelConsumptionRatio
			if (ButtonState[0] == 201) {
				if (BK.FuelConsumptionRatio < 125) BK.FuelConsumptionRatio++;
				ButtonState[0] = 100;
			}
			if (ButtonState[1] == 201) {
				if (BK.FuelConsumptionRatio > 75)  BK.FuelConsumptionRatio--;
				ButtonState[1] = 100;
			}
		}	
			break;
		case 3: {  // ce_errors — сброс длинным Up
			if (ButtonState[0] == 202) {
				for (uint8_t i = 0; i < MAX_CE_BITS_COUNT; i++) { BK.CountCE[i] = 0; }
				beep_short();
				ButtonState[0] = 100;
			}
		}	
			break;
		case 4: {   // time_set
			if (BK.TimeSetState == 0) {
				if (ButtonState[0] == 202) {         // долгое UP → старт
					RTC_Time now;
					rtc_get_time(&now);
					BK.HoursBox  = now.hour;
					BK.MinuteBox = now.minute;
					BK.TimeSetState = 1;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[3] == 201) {         // Left → выход
					BK.TimeSetState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[3] = 100;
				}
			}
			else if (BK.TimeSetState == 1) {
				if (ButtonState[0] == 201) {
					BK.HoursBox = (BK.HoursBox + 1) % 24;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[1] == 201) {
					BK.HoursBox = (BK.HoursBox + 23) % 24;
					beep_short();
					ButtonState[1] = 100;
				}
				if (ButtonState[2] == 201) {          // Right → к минутам
					BK.TimeSetState = 2;
					beep_short();
					ButtonState[2] = 100;
				}
				if (ButtonState[3] == 201) {          // Left → отмена
					BK.TimeSetState = 0;
					beep_short();
					ButtonState[3] = 100;
				}
			}
			else if (BK.TimeSetState == 2) {
				if (ButtonState[0] == 201) {
					BK.MinuteBox = (BK.MinuteBox + 1) % 60;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[1] == 201) {
					BK.MinuteBox = (BK.MinuteBox + 59) % 60;
					beep_short();
					ButtonState[1] = 100;
				}
				if (ButtonState[2] == 201) {          // Right → сохранение
					rtc_set_time(BK.HoursBox, BK.MinuteBox, 0);
					BK.TimeSetState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[2] = 100;
				}
				if (ButtonState[3] == 201) {          // Left → назад к часам
					BK.TimeSetState = 1;
					beep_short();
					ButtonState[3] = 100;
				}
			}
		}	
			break;
		case 5: {  // tm1637_mode
			if (ButtonState[0] == 201) {
				BK.TM1637DataType = (BK.TM1637DataType + 1) % 9;
				eeprom_update_byte((uint8_t*)EEPROM_TM1637_TYPE_ADDR, BK.TM1637DataType);
				beep_short();
				ButtonState[0] = 100;
			}
			if (ButtonState[1] == 201) {
				BK.TM1637DataType = (BK.TM1637DataType + 8) % 9;
				eeprom_update_byte((uint8_t*)EEPROM_TM1637_TYPE_ADDR, BK.TM1637DataType);
				beep_short();
				ButtonState[1] = 100;
			}
		}
			break;		
		case 6: {  // Меню настроек
			// Навигация по меню (короткие RIGHT / LEFT)
			if (ButtonState[2] == 201) { // RIGHT
				if (BK.SettingsCursor < 3) BK.SettingsCursor++;
				else BK.SettingsCursor = 0;
				beep_short();
				ButtonState[2] = 100;
			}
			if (ButtonState[3] == 201) { // LEFT
				if (BK.SettingsCursor > 0) BK.SettingsCursor--;
				else BK.SettingsCursor = 3;
				beep_short();
				ButtonState[3] = 100;
			}

			// Изменение значения (UP / DOWN)
			
			if (ButtonState[0] == 201) { // UP
				if (BK.SettingsCursor == 0) { 
					if (BK.SPEED_CHIME_LIMIT < 200) BK.SPEED_CHIME_LIMIT++;
					eeprom_update_byte((uint8_t*)EEPROM_SPEED_LIMIT_ADDR, BK.SPEED_CHIME_LIMIT);
				}
				if (BK.SettingsCursor == 1) { 
					uint8_t light = read_ADC(ADC_PHOTO_CHANNEL) >> 2;
					uint8_t idx = (light < 128) ? 1 : 0;
					if (BK.BrightLCD[idx] + 10 <= 255) BK.BrightLCD[idx] += 10;
					else BK.BrightLCD[idx] = 255;
					
					eeprom_update_byte((uint8_t*)(20 + idx), BK.BrightLCD[idx]); // Сохраняем порог!
					
					BK.BrightLCD[2] = calc_target_bright(); // Пересчитываем яркость
					apply_brightness(BK.BrightLCD[2]);      // Применяем
					BK.BrightManualTimer = 3000;            // Блокируем автояркость на 3 сек
				}
				beep_short();
				ButtonState[0] = 100;
			}
			
			if (ButtonState[1] == 201) { // DOWN
				if (BK.SettingsCursor == 0) { 
					if (BK.SPEED_CHIME_LIMIT > 10) BK.SPEED_CHIME_LIMIT--;
					eeprom_update_byte((uint8_t*)EEPROM_SPEED_LIMIT_ADDR, BK.SPEED_CHIME_LIMIT);
				}
				if (BK.SettingsCursor == 1) { 
					uint8_t light = read_ADC(ADC_PHOTO_CHANNEL) >> 2;
					uint8_t idx = (light < 128) ? 1 : 0;
					if (BK.BrightLCD[idx] >= 10) BK.BrightLCD[idx] -= 10;
					else BK.BrightLCD[idx] = 0;
					
					eeprom_update_byte((uint8_t*)(20 + idx), BK.BrightLCD[idx]);
					
					BK.BrightLCD[2] = calc_target_bright();
					apply_brightness(BK.BrightLCD[2]);
					BK.BrightManualTimer = 3000;
				}
				beep_short();
				ButtonState[1] = 100;
			}

			// Сброс (Долгое UP)
			if (ButtonState[0] == 202) { // Long UP
				if (BK.SettingsCursor == 2) { BK.EngineHours = 0; eeprom_update_dword((uint32_t*)16, 0); }
				if (BK.SettingsCursor == 3) { BK.OilChangeHours = 0; eeprom_update_dword((uint32_t*)EEPROM_OIL_CHANGE_ADDR, 0); }
				ButtonState[0] = 100;
			}

			// === ВЫХОД ИЗ МЕНЮ (ДОЛГИЕ НАЖАТИЯ) ===
			if (ButtonState[3] == 202) { // Long LEFT -> Назад (экран 3)
				BK.ScreenMode = 5;
				BK.ScreenChange = -1;
				ButtonState[3] = 100;
			}
			if (ButtonState[2] == 202) { // Long RIGHT -> Вперед (экран 5)
				BK.ScreenMode = 7;
				BK.ScreenChange = 1;
				ButtonState[2] = 100;
			}
		}	
			break;
		case 7: {  // fuel_tank_cal
			if (BK.FuelTankCalState == 0) {
				if (ButtonState[0] == 201) {          // UP — начать калибровку
					BK.FuelTankCalState = 1;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[2] == 201) {          // RIGHT — следующий экран (7 -> 8 -> 0)
					BK.ScreenChange = 1;
					BK.ScreenMode = (BK.ScreenMode >= 8) ? 0 : (BK.ScreenMode + 1);
					ButtonState[2] = 100;
				}
				if (ButtonState[3] == 201) {          // LEFT — выход на главный экран
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[3] = 100;
				}
			}
			else if (BK.FuelTankCalState >= 1 && BK.FuelTankCalState <= TANK_CAL_POINTS) {
				if (ButtonState[0] == 201) { // UP — замер + вперёд
					uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);   // усреднение, как в рабочем коде датчиков
					ADC_Tank[BK.FuelTankCalState - 1] = adc;
					BK.FuelTankCalState++;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[1] == 201) { // DOWN — шаг назад
					if (BK.FuelTankCalState > 1) { BK.FuelTankCalState--; }
					beep_short();
					ButtonState[1] = 100;
				}
				if (ButtonState[3] == 201) { // LEFT — отмена и выход (без сохранения)
					sensors_load_tank();
					BK.FuelTankCalState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[3] = 100;
				}
			} 
			/*Что происходит: У тебя в configuration.h написано #define TANK_CAL_POINTS 41. 
			Это значит, что точек всего 41 (от 0 до 40 литров).
			BK.FuelTankCalState - 1 — это индекс массива. Так как массивы в C начинаются с нуля, 
			то для шага 1 мы записываем в ADC_Tank[0] (это 0 литров), для шага 2 — в ADC_Tank[1] 
			(1 литр) и так далее до 40 литров.
			UP — замеряет текущее напряжение и запоминает его для этого литража, 
			затем переключает экран на следующий шаг.
			DOWN — позволяет вернуться на шаг назад, если ты ошибся (например, 
			налил слишком много бензина и хочешь перемерить предыдущую точку).*/
			else {   // финиш — сохранить и выйти
				if (ButtonState[0] == 201 || ButtonState[1] == 201 || ButtonState[3] == 201) {
					sensors_save_tank();
					BK.FuelTankCalState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[0] = ButtonState[1] = ButtonState[3] = 100;
				}
			}
		}	
			break;
		case 8: {  // oil_pressure_cal
			if (BK.OilPressureCalState == 0) {
				if (ButtonState[0] == 201) {          // UP — начать
					BK.OilPressureCalState = 1;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[2] == 201) {          // RIGHT — следующий экран (8 -> 0)
					BK.ScreenChange = 1;
					BK.ScreenMode = (BK.ScreenMode >= 8) ? 0 : (BK.ScreenMode + 1);
					ButtonState[2] = 100;
				}
				if (ButtonState[3] == 201) {          // LEFT — выход на главный экран
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[3] = 100;
				}
			}
			else if (BK.OilPressureCalState >= 1 && BK.OilPressureCalState <= OIL_CAL_POINTS) {
				if (ButtonState[0] == 201) {          // UP — замер + вперёд
					uint16_t adc = read_ADC_avg(ADC_OIL_CHANNEL);    // усреднение, как в рабочем коде датчиков
					ADC_Oil[BK.OilPressureCalState - 1] = adc;
					BK.OilPressureCalState++;
					beep_short();
					ButtonState[0] = 100;
				}
				if (ButtonState[1] == 201) {          // DOWN — шаг назад
					if (BK.OilPressureCalState > 1) { BK.OilPressureCalState--; }
					beep_short();
					ButtonState[1] = 100;
				}
				if (ButtonState[3] == 201) {          // LEFT — отмена и выход (без сохранения)
					sensors_load_oil();
					BK.OilPressureCalState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[3] = 100;
				}
			}
			else {   // финиш — сохранить и выйти
				if (ButtonState[0] == 201 || ButtonState[1] == 201 || ButtonState[3] == 201) {
					sensors_save_oil();
					BK.OilPressureCalState = 0;
					BK.ScreenMode = 0;
					BK.ScreenChange = -1;
					beep_short();
					ButtonState[0] = ButtonState[1] = ButtonState[3] = 100;
				}
			}
		}	
			break;
	}
}


void buttons_clear() {
	if (PIN_READ(BUTTON_UP_PIN) && ButtonState[0] > 200) {ButtonState[0] = 100;}
	if (PIN_READ(BUTTON_DOWN_PIN) && ButtonState[1] > 200) {ButtonState[1] = 100;}
	if (PIN_READ(BUTTON_RIGHT_PIN) && ButtonState[2] > 200) {ButtonState[2] = 100;}
	#ifndef ENCODER_CONTROL
		if (PIN_READ(BUTTON_LEFT_PIN) && ButtonState[3] > 200) {ButtonState[3] = 100;}
	#endif
}

// Вызов каждые 25 мс.
void buttons_update() {
	button_read(0, PIN_READ(BUTTON_UP_PIN));
	button_read(1, PIN_READ(BUTTON_DOWN_PIN));
	button_read(2, PIN_READ(BUTTON_RIGHT_PIN));
	#ifndef ENCODER_CONTROL
		button_read(3, PIN_READ(BUTTON_LEFT_PIN));
	#endif
}

static void button_read(uint8_t N, uint8_t State) {
	if (ButtonState[N] < 100) {
		if (!State) {
			ButtonState[N]++;
			if (ButtonState[N] >= 60) {ButtonState[N] = 202;}	// Длиное нажатие.
		}
		else {
			if (ButtonState[N] >= 2) {ButtonState[N] = 201;}	// Короткое нажатие.
		}
		return;
	}

	if (ButtonState[N] < 150 && State) {
		ButtonState[N]++;
		if (ButtonState[N] >= 108) {
			ButtonState[N] = 0;		// Сброс состояния кнопки.
		}
		return;		
	}
}
