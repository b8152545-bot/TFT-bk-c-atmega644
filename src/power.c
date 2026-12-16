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
#include <avr/io.h>
#include <avr/interrupt.h>   // ← для cli() / sei()
#include <avr/wdt.h>
#include <util/delay.h>

#include "power.h"
#include "bkdata.h"
#include "configuration.h"
#include "display.h"
#include "eeprom.h"
#include "functions.h"
#include "fonts.h"           // ← для u8g2_font_helvB10_tn
#include "macros.h"
#include "oled.h"
#include "pinout.h"
#include "adc.h"
#include "tm1637.h"
#include "timers.h"


// ---- Параметры звука критической аварии (в миллисекундах) ----
// Паттерн: пищим ALARM_BEEP_ON_MS, затем молчим ALARM_BEEP_OFF_MS.
#ifndef ALARM_BEEP_ON_MS
	#define ALARM_BEEP_ON_MS   150
#endif
#ifndef ALARM_BEEP_OFF_MS
	#define ALARM_BEEP_OFF_MS  150
#endif

//---------------------------------------------------------
// Программный сброс через watchdog: MCU уйдёт в reset
// через 15 мс, если не успеет сделать wdt_reset().
//---------------------------------------------------------
void soft_reset(void) {
	cli();
	wdt_enable(WDTO_15MS);
	while (1) { }
}

//---------------------------------------------------------
// Отслеживание зажигания и режима день/ночь.
//
// ⚠️ Полярность входа зажигания (PC6):
//    Принято: ON = HIGH (соответствует оригинальному коду).
//    Внешняя схема должна притягивать пин к земле, когда
//    зажигание выключено (или, если pull-up включён и внешнего
//    pull-down нет, пин всегда HIGH = «зажигание включено» —
//    безопасный режим для стенда).
//---------------------------------------------------------
void power_n_light_status(void) {
	if (!PIN_READ(INT_IGN_PIN)) {
		power_off();          // зажигание выключено (LOW) → shutdown
	}

	#ifdef AUTO_BRIGHT_ENABLE
		uint16_t light = read_ADC_avg(ADC_PHOTO_CHANNEL);
		BK.BrightMode = (light < 512) ? 1 : 0;   // 1 = ночь, 0 = день
	#endif
}

void apply_brightness(uint8_t lcd_val) {
    // --- 1. TFT ПОДСВЕТКА (OC2B) ---
    // Так как TOP таймера теперь 155 (из-за бузера), 
    // пересчитываем 0..255 в 0..155 для плавной регулировки.
    uint8_t pwm_tft = (uint8_t)(((uint16_t)lcd_val * 155) / 255);
    
    // Если яркость 0, принудительно тушим
    if (lcd_val == 0) {
        pwm_tft = 0;
    }
    
    OCR2B = pwm_tft;
    // На всякий случай убеждаемся, что ШИМ на OC2B подключен
    //TCCR2A |= (1 << COM2B1);   - это включается дальше в коде.

    // --- 2. ПРИБОРКА (PD5 / OC1A) ---
    #ifndef PWM_PANEL_AT_LCD_MAX
        #define PWM_PANEL_AT_LCD_MAX   30     // ярко днём

    #endif
    #ifndef PWM_PANEL_AT_LCD_MIN
        #define PWM_PANEL_AT_LCD_MIN  255     // гаснет ночью

    #endif
    #ifndef PWM_PANEL_CURVE
        #define PWM_PANEL_CURVE  2
    #endif
	
    uint32_t x = lcd_val;   // 0..255
    #if PWM_PANEL_CURVE == 2
        x = (x * x) / 255;  // Нелинейная (квадратичная) кривая
    #endif

    uint8_t pwm_val = (uint8_t)(
        PWM_PANEL_AT_LCD_MIN
        - (x * (PWM_PANEL_AT_LCD_MIN - PWM_PANEL_AT_LCD_MAX)) / 255
    );
    OCR1A = pwm_val;

    // --- 3. TM1637 ---
    #ifdef TM1637_ENABLE
        uint8_t tm_val = (uint8_t)(((uint16_t)lcd_val * 7 + 127) / 255);
        static uint8_t last_tm = 0xFF;
        if (tm_val != last_tm) {
            last_tm = tm_val;
            tm1637_set_brightness(tm_val);
        }
    #endif
}

uint8_t calc_target_bright(void) {
    uint8_t light = read_ADC_avg(ADC_PHOTO_CHANNEL) >> 2;   // 0..255

    int32_t span = (int32_t)BK.BrightLCD[0] - (int32_t)BK.BrightLCD[1];
    if (span <= 0) span = 1;

    // Используем макрос из configuration.h
    int32_t target = ((int32_t)light - (int32_t)BK.BrightLCD[1])
                   * (255 - LCD_MIN_BRIGHTNESS) / span + LCD_MIN_BRIGHTNESS;

    if (target < LCD_MIN_BRIGHTNESS) target = LCD_MIN_BRIGHTNESS;
    if (target > 255)                target = 255;
    return (uint8_t)target;
}
//---------------------------------------------------------
// Плавная регулировка яркости OLED и приборной панели.
// Вызывать периодически (раз в ~150 мс).
//---------------------------------------------------------
/*Как правильно настраивать (объясни пользователю)
Зайди на главный экран, положи руку рядом с фоторезистором — но не закрывай полностью.
 Смотри на draw_config_box: Light должно быть примерно 100-200.
Жми UP/DOWN — яркость изменится мгновенно (шаг 10).
Закрой фоторезистор полностью — увидишь, что яркость уходит к минимуму. 
Если минимум слишком яркий — сними руку, потом снова закрой, 
и при полностью закрытом жми DOWN, чтобы уменьшить 
B[1]
.
Открой на полный свет — то же самое для B[0], но если хочешь, 
чтобы «день» начинался раньше — уменьши 
B[0]
.*/
void lcd_auto_bright(void) {
    #ifdef AUTO_BRIGHT_ENABLE
        if (BK.BrightManualTimer > 0) return;

        uint8_t target = calc_target_bright();
        int16_t diff = (int16_t)target - (int16_t)BK.BrightLCD[2];
		// Теперь от 30 до 255 — ~3.4 секунды (в 10 раз быстрее). 
		// Если всё ещё медленно — ставь 20 (тогда ~1.7 сек).
        if (diff > 10)      BK.BrightLCD[2] += 10;
        else if (diff < -10) BK.BrightLCD[2] -= 10;
        else                 BK.BrightLCD[2] = target;

        apply_brightness(BK.BrightLCD[2]);
    #endif
}
//---------------------------------------------------------
// Колокольчик AE86: писк при движении на ручнике.
// Вызывать раз в 10 мс.
//---------------------------------------------------------
static uint8_t  ChimeCounter = 0;
static uint8_t  ChimeState   = 0;   // 0 = idle, 1 = beep ON, 2 = beep OFF

void speed_chime(void) {
	#ifdef INT_HAND_BRAKE
		uint16_t spd = build_speed(29);   // десятые доли км/ч

		// Триггер: ручник + движение ЛИБО превышение лимита скорости
		uint8_t trigger = 0;

		if (PIN_READ(INT_HAND_BRAKE) && spd > 30) {              // > 3.0 км/ч
			trigger = 1;
		}
		if (BK.SPEED_CHIME_LIMIT > 0 && spd > (uint16_t)BK.SPEED_CHIME_LIMIT * 10) {
			trigger = 1;
		}

			switch (ChimeState) {
			case 0:
				if (trigger) {
					buzzer_set_freq(2000);   // ВКЛ (2000 Гц)
					ChimeCounter = 0;
					ChimeState = 1;
				}
				break;
			case 1:
				ChimeCounter++;
				if (ChimeCounter >= 15) {         // 150 мс пищим
					buzzer_set_freq(0);      // ВЫКЛ
					ChimeCounter = 0;
					ChimeState = 2;
				}
				break;
			case 2:
				ChimeCounter++;
				if (ChimeCounter >= 30) {         // 300 мс тишина
					ChimeCounter = 0;
					ChimeState = 0;
				}
				break;
		}
	#endif
}

//---------------------------------------------------------
// Прерывистый звук критической аварии (давление масла / ручник на скорости).
//   active = 1 — авария активна, 0 — снята.
//   dt     — прошедшее время в мс (берётся из главного цикла).
//
// Неблокирующий генератор: ALARM_BEEP_ON_MS пищим → ALARM_BEEP_OFF_MS молчим.
// Пока авария активна, бузером владеет ТОЛЬКО эта функция.
//---------------------------------------------------------
void alarm_beep(uint8_t active, uint16_t dt) {
	#ifdef BUZZER_PIN
		static uint16_t acc = 0;
		static uint8_t  on  = 0;
		static uint8_t  was = 0;

		if (!active) {
			// Авария снята — один раз глушим и сбрасываем фазу.
			if (was) {
				buzzer_set_freq(0);
			}
			was = 0;
			acc = 0;
			on  = 0;
			return;
		}

		if (!was) {
			// Фронт аварии: сразу первый «пик», без задержки.
			was = 1;
			on  = 1;
			acc = 0;
			buzzer_set_freq(2000);
		}

		acc += dt;

		if (on) {
			if (acc >= ALARM_BEEP_ON_MS) {
				acc = 0;
				on  = 0;
				buzzer_set_freq(0);
			}
		} else {
			if (acc >= ALARM_BEEP_OFF_MS) {
				acc = 0;
				on  = 1;
				buzzer_set_freq(2000);
			}
		}
	#endif
}

//---------------------------------------------------------
// Надпись «POWER OFF» (когда поездка была короткой).
//---------------------------------------------------------
static void show_power_off_msg(void) {
	oled_clear_buffer();
	oled_set_font(u8g2_font_helvB08_tr);

	const char msg[] = "POWER OFF";

	uint8_t w = 0;
	for (uint8_t i = 0; i < 9; i++) {
		uint8_t cw = oled_get_char_width(msg[i]);
		if (cw) { w += cw + FontSpace; }
	}
	if (w >= FontSpace) { w -= FontSpace; }

	uint8_t x = (128 - w) >> 1;
	for (uint8_t i = 0; i < 9; i++) {
		uint8_t cw = oled_print_char(x, 28, msg[i]);
		if (cw) { x += cw + FontSpace; }
	}
	oled_send_buffer();
}

//---------------------------------------------------------
// Штатное выключение БК.
//
// 1. Сохраняем EEPROM.
// 2. Показываем финальный экран (30 сек если ехали, иначе 2 сек).
// 3. Отключаем дисплей, подсветку, реле питания.
// 4. Ждём восстановления зажигания (если MCU ещё на питании) → reset.
//
// ⚠️ В DEBUG_MODE функция возвращается сразу — чтобы не отключаться
//    на столе при отладке.
//---------------------------------------------------------
void power_off(void) {
	#ifdef DEBUG_MODE
		return;
	#endif

	if (PIN_READ(INT_IGN_PIN)) return;

	// === СРАЗУ гасим приборку, стрелки, TM1637 ===
	OCR1A = 255;   // HIGH = приборка ВЫКЛ (инверсный драйвер)                 // Панель OFF
	//PORTD |= (1 << 4);         // Стрелки OFF (HIGH)
	SET_PIN_MODE_OUTPUT(PWM_ARROW_PIN);
	#ifdef TM1637_ENABLE
		tm1637_set_brightness(0);
		tm1637_clear();
	#endif

	// Сохраняем EEPROM
	update_eeprom(0);

		// Финальный экран (TFT горит)
	// Если проехали больше 100 метров — показываем статистику поездки
	if (BK.DistRide > 100) {
		for (uint8_t i = 0; i < 30; i++) {   // 30 секунд (как в оригинале)
			if (PIN_READ(INT_IGN_PIN)) { soft_reset(); }
			draw_finish();
			_delay_ms(1000);                 // 1 секунда
			wdt_reset();
		}
	} else {
		// Если проехали меньше 100 метров — просто пишем "POWER OFF" / "ВЫКЛЮЧЕНИЕ"
		for (uint8_t i = 0; i < 3; i++) {    // 3 секунды (как в оригинале)
			if (PIN_READ(INT_IGN_PIN)) { soft_reset(); }
			show_power_off_msg();
			_delay_ms(1000);                 // 1 секунда
			wdt_reset();
		}
	}

	// Гасим TFT
	oled_set_contrast(0);
	oled_clear_buffer();
	oled_send_buffer();

	// Отпускаем реле питания
	SET_PIN_HIGH(POWER_RELAY_PIN);

	// Ждём восстановления зажигания
	while (!PIN_READ(INT_IGN_PIN)) {
		wdt_reset();
		_delay_ms(200);
	}

	soft_reset();
}

// Короткий писк при нажатии кнопки
void beep_short(void) {
    #ifdef BUZZER_PIN
		buzzer_set_freq(2000);
        _delay_ms(20);      // 20 мс — приятный короткий щелчок
		buzzer_set_freq(0);
    #endif
}