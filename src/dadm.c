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
// Подключение бибилиотек
#include <stdint.h>			// Коротние название int.
#include <avr/io.h>				// Названия регистров и номера бит.

#include "dadm.h"			// Свой заголовок.
#include "functions.h"		// Вспомогательные функции.
#include "macros.h"			// Макросы.
#include "pinout.h"			// Начначение выводов контроллера.
#include "bkdata.h"			// Структура с данными.
#include "configuration.h"
#include "uart.h" // <--- ДОБАВИТЬ В НАЧАЛО ФАЙЛА

#ifdef INT_OIL_PIN
	extern int16_t AlarmBoxTimer;		// Счетчики времени из main.
	uint8_t OilPressureState = 0;		// Состояние ДАДМ.
	uint8_t AlarmShowed = 0;			// Флаг, что состояние было отображено на экране.
	uint8_t OilPressureAlarm = 0; // Глобальный флаг аварии

	void update_oil_alarm(uint16_t dt) {
		static uint16_t alarm_timer = 0;
		int16_t rpm = build_unsigned_int(1);

		// Если нет валидных данных от SECU, не проверяем масло!
		if (DataStatus != 2) {
			OilPressureAlarm = 0;
			return;
		}

		if (rpm > 400) {
			// Двигатель крутится
			if (OilPressureState == 8 || OilPressureState == 16) {
				// Давления нет (или обрыв) — тикает таймер
				if (alarm_timer < OIL_PRESSURE_DELAY_MS) {
					alarm_timer += dt;
				} else {
					OilPressureAlarm = 1; // Время вышло — АВАРИЯ!
				}
			} else {
				// Давление в норме — сбрасываем
				OilPressureAlarm = 0;
				alarm_timer = 0;
			}
		} else {
			// Двигатель заглушен (или не крутится) — сбрасываем
			OilPressureAlarm = 0;
			alarm_timer = 0;
		}
	}

	void test_oil_pressure(uint8_t Mode) {
		if (!Mode) {
			// При старте: если пин в воздухе (HIGH) — обрыв провода. 
			// Если на земле (LOW) — это нормально для заглушенного мотора.
			if (PIN_READ(INT_OIL_PIN)) { OilPressureState = 16; }
			else { OilPressureState = 8; } 
			return;
		}
		
		// В рабочем режиме:
		// Если был обрыв при старте, не сбрасываем его автоматически (нужно проверить проводку)
		if (OilPressureState == 16) { return; }

		if (!PIN_READ(INT_OIL_PIN)) {
			OilPressureState = 8;   // На земле — давления нет (мотор заглушен или авария)
		} else {
			OilPressureState = 0;   // Пин подтянулся вверх — давление есть!
		}
	}


	uint8_t get_oil_pressure_state() {
		// Сброс состояния датчика на экране ошибок CE.
		if (BK.ScreenMode == 3 && OilPressureState == 16) {OilPressureState = 0;}

		uint16_t RPM = build_unsigned_int(1);
		if (RPM > 400 && OilPressureState) {
			// Сброс после отображения аварии и нормализации давления.
			if (AlarmShowed) {
				if (AlarmBoxTimer < 0 &&OilPressureState == 8 && PIN_READ(INT_OIL_PIN)) {
					OilPressureState = 0;
					AlarmShowed = 0;
				}
			}
			else {
				AlarmBoxTimer = 1;
				AlarmShowed = 1;
			}
			return OilPressureState;
		}
		return 0;
	}
#endif
