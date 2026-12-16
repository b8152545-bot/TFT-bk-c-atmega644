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
#include <stdint.h>
#include <string.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>

#include "display.h"
#include "oled.h"
#include "blocks.h"
#include "bkdata.h"
#include "macros.h"
#include "configuration.h"
#include "functions.h"
#include "pictograms.h"
#include "fonts.h"
#include "textutils.h"
#include "adc.h"
#include "rtc.h"
#include "tm1637.h"
#include "sensors.h"
#include "macros.h"
#include "pinout.h"
#include "timers.h"
#include "i2c.h"

extern volatile uint8_t MainTimer; // Основной счетчики времени из main.

// Экран приветствия
void draw_init() {
    #define STEP_DELAY_LCD     30   // мс30
    #define STEP_DELAY_TM1637  80   // мс105

	tm1637_clear();
    // 1. Сначала гасим подсветку перед любой отрисовкой
    oled_set_contrast(0);

    // 2. Рисуем логотип (экран чёрный, подсветка выключена)
    oled_clear_buffer();
    oled_draw_xbmp(19, 0, Wait_bits, Wait_width, Wait_height);
	buzzer_set_freq(0);   // выключаем бузер
    oled_send_buffer();   // отсылаем в дисплей логотип
	
    // Стало (BrightLCD[2] уже вычислена в power_on):
    uint8_t target_bright = BK.BrightLCD[2];
    if (target_bright < 10) target_bright = 200;   // только аварийный дефолт
	TCCR2A |= (1u << COM2B1);     // старт щим подсветки
    // Шаг яркости: доходим до максимума к 31-му шагу
    uint8_t step_lcd = (target_bright + 30) / 31;
    if (step_lcd == 0) step_lcd = 1;

    // 4. Инициализация TM1637
    #ifdef TM1637_ENABLE
        tm1637_set_brightness(0);
        uint16_t InitSegmentTimer = 0;
        uint8_t Data[4] = {0, 0, 0, 0};
        static const uint8_t Segment[] PROGMEM = {
			0x01, 0x03, 0x07, 0x0F, 0x1E, 0x3C,
			0x39, 0x31, 0x21, 0x01
		};
    #endif

    uint16_t InitLCDTimer = 0;
    uint8_t BrightTMP = 0;
    uint8_t State = 0;
    uint8_t i = 0;
    uint8_t j = 0;

    // 5. Цикл анимации
    // spin_guard — страховка: если 1мс-тик (MainTimer) по какой-то причине
    // не идёт, условие выхода (j >= 42) никогда не выполнится и получим
    // вечный цикл. Считаем итерации подряд без тика и принудительно выходим.
    uint32_t spin_guard = 0;
    while (1) {
        wdt_reset();

        uint8_t elapsed = 0;
        cli();
            elapsed = MainTimer;
            MainTimer = 0;
        sei();

        if (elapsed) { spin_guard = 0; }
        else if (spin_guard < 400000UL) { spin_guard++; }
        if (spin_guard >= 400000UL) { break; }   // таймер мёртв — не висим

        InitLCDTimer += elapsed;
        #ifdef TM1637_ENABLE
            InitSegmentTimer += elapsed;
        #endif

        // --- Плавное зажигание подсветки ---
        if (InitLCDTimer >= (STEP_DELAY_LCD)) {
            InitLCDTimer = 0;
            if (j < 42) {
                uint16_t tmp = (uint16_t)j * step_lcd;
                if (tmp > target_bright) tmp = target_bright;
                BrightTMP = (uint8_t)tmp;
                oled_set_contrast(BrightTMP);

                // Плавная синхронизация TM1637 с TFT
                #ifdef TM1637_ENABLE
                    uint8_t tm_bright = (uint8_t)(((uint16_t)BrightTMP * 7 + 127) / 255);
                    tm1637_set_brightness(tm_bright);
                #endif

                j++;
            } else break;
        }

        // --- Анимация сегментов TM1637 ---
        #ifdef TM1637_ENABLE
        if (InitSegmentTimer >= STEP_DELAY_TM1637) {
            InitSegmentTimer = 0;

            if (State == 0) {
                for (uint8_t k = 0; k < 4; k++) Data[k] = pgm_read_byte(&Segment[i]);
                tm1637_set_segments(Data);
                i++;
                if (i >= 9) { State = 1; i = 0; }
		    } else if (State == 1) {
				if (i == 0) {
					// Первый кадр: оставляем только сегмент A во всех разрядах
					for (uint8_t k = 0; k < 4; k++) {
						Data[k] = 0x01;
					}
				} else {
					// Последовательно гасим A:
					// тысячный, сотый, десятый и последний разряды
					Data[i - 1] = 0x00;
				}
				tm1637_set_segments(Data);
				i++;
				// После погасания последнего разряда завершаем анимацию
				if (i > 4) {
					State = 2;
					i = 0;
				}
			} 
        }
        #endif
    }

    // 6. Финальная яркость
    oled_set_contrast(target_bright);
    #ifdef TM1637_ENABLE
        tm1637_set_brightness((uint8_t)(((uint16_t)target_bright * 7 + 127) / 255));
    #endif
    oled_disable_clip_window();
}

// Отрисовка блока настройки яркости (по центру экрана)
void draw_config_box(void) {
    // 1. Рисуем белый фон (Mode 0 = установка пикселей)
    oled_draw_box(43, 22, 42, 21, 0);

    // 2. Переключаемся в режим "стирания" (Mode 2 = чёрный текст)
    oled_draw_mode(2);

    // 3. Читаем освещённость (переводим 0..1023 в 0..255)
    uint8_t light = read_ADC_avg(ADC_PHOTO_CHANNEL) >> 2;
    uint8_t idx = (light < 128) ? 1 : 0; // Темно → нижний порог [1], Светло → верхний [0]

    char str1[10];
    char str2[4];
    uint8_t n1, n2, n3;

    // Формат первой строки: "Light - Limit" (например: "128- 30")
    n1 = fmt_s(str1, light, 3);
    str1[n1++] = '-';
    n2 = fmt_s(str1 + n1, BK.BrightLCD[idx], 3);
    n1 += n2;

    // Формат второй строки: Текущая яркость (например: "120")
    n3 = fmt_s(str2, BK.BrightLCD[2], 3);

    // Выводим первую строку (мелкий шрифт)
    oled_set_font(u8g2_font_haxrcorp4089_tn);
    uint8_t w1 = str_width(str1, n1);
    str_left(43 + (42 - w1) / 2, 22 + 2, str1, n1);

    // Выводим вторую строку (крупный шрифт)
    oled_set_font(u8g2_font_helvB12_tn);
    uint8_t w2 = str_width(str2, n3);
    str_left(43 + (42 - w2) / 2, 22 + 10, str2, n3);

    // 4. Возвращаем нормальный режим (рисовать белым)
    oled_draw_mode(0);
}

// Основной экран
void draw_lcd_main() {
	if (!BK.ScreenChange) {oled_clear_buffer();}

	//TCCR2B |= (1 << COM2B1);

	// Линии разметки
	oled_draw_h_line(0, 21, 128);
	oled_draw_h_line(0, 43, 128);
	oled_draw_v_line(42, 0, 64);
	oled_draw_v_line(85, 0, 64);

	// ========================== Блоки данных ==========================
	draw_ff_fc_f(0, 0);			// Мгновенный расход топлива (F)
	draw_water_temp_f(0, 22);	// Температура ОЖ (F)
	draw_airtemp_f(0, 44, 0);       // Температура воздуха на впуске (F)  
 

    draw_map_f(43, 0);			// ДАД (F)
    draw_trottle_f(43, 22);		// ДПДЗ / РХХ (F)
    draw_salon_temp_f(43, 44);   // DS18b20 (F)

    
	#ifdef DEBUG_MODE
		//draw_fuel_tank_level(86, 0);
		draw_debag_fuel (86, 0);	// отладка АЦП + литр
		draw_debag_oil (86, 44);
		//draw_oil_pressure(86, 44);   // давления масла
	#else
		draw_fuel_tank_level(86, 0); // топливный бак
		draw_oil_pressure(86, 44);   // давления масла
	#endif
    draw_battery_f(86, 22);      // Напряжение сети (F) 
    

	// ========================== Блоки данных ==========================

	//draw_error_box();	// Индикация ошибок.
	oled_send_buffer();
}

// Второй экран
void draw_lcd_second() {
	if (!BK.ScreenChange) {oled_clear_buffer();}

	// Сетка 3 колонки, 3 строки
	oled_draw_h_line(0, 21, 128);
	oled_draw_h_line(0, 43, 128);
	oled_draw_v_line(42, 0, 64);
	oled_draw_v_line(85, 0, 21);

	// Колонка 1 (левая)
	draw_rpm_f(0, 0);
	draw_speed_f(0, 22);
	draw_water_temp_f(0, 44);

	// Колонка 2 (центр)
	draw_angle_f(43, 0);           	// Угол
	draw_afc_f_1(43, 22);			// Средний расход топлива суточный 
	draw_distance_f_1(43, 44);    // Суточный пробег

	// Колонка 3 (правая)
	draw_inj_duty_f(86, 0);			// Загрузка форсунок (F)

	//draw_error_box();
	oled_send_buffer();
}

// Экран замера разгона.
// Экран замера разгона.
// Режимы: 0 - ждём старта, 1 - готов, 2 - замер идёт (0-100), 12 - замер идёт (60-100),
//         3 - завершён, 4 - провал.
void lcd_acceleration(void) {
	static uint8_t  Mode        = 0;
	static uint8_t  StartSpeed  = 0;
	static uint32_t Timer       = 0;
	static uint16_t A30         = 0;
	static uint16_t A60         = 0;
	static uint16_t A100        = 0;
	static uint16_t PrevSpeed   = 0;

	uint16_t Speed = build_speed(29);   // десятые доли км/ч

	if (Mode == 0) {
		// Скорость 0 → замер 0-100, скорость >0 → замер 60-100
		if (Speed > 5) { StartSpeed = 60; } else { StartSpeed = 0; }   // > 0.5 км/ч
		Timer = 0;
		Mode = 1;
	}

	if (Mode == 1) {
		// Ждём начала движения
		if (StartSpeed == 0 && Speed < 10 && PrevSpeed >= 10) {        // < 1.0 км/ч
			// Были в движении → сброс на 0
			Timer = 0;
		} else if (Speed > (uint16_t)(StartSpeed + 1) * 10) {
			Mode = (StartSpeed == 60) ? 12 : 2;
			Timer = 0;
			A30 = A60 = A100 = 0;
		}
	}

	if (Mode == 2) {
		if (Speed >= 300 && PrevSpeed < 300) { A30 = Timer; }
		if (Speed >= 600 && PrevSpeed < 600) { A60 = Timer; }
		if (Speed >= 1000 && PrevSpeed < 1000) {
			A100 = Timer;
			Mode = 3;
		}
	}

	if (Mode == 12) {
		if (Speed >= 1000 && PrevSpeed < 1000) {
			A100 = Timer;
			Mode = 3;
		}
	}

	// Таймер (100 мс на тик, так как draw вызывается раз в 100 мс в loop)
	if (Mode == 2 || Mode == 12) {
		Timer += 100;
		if (Timer > 65500) { Mode = 4; }
	}

	PrevSpeed = Speed;

	// ========== Отрисовка ==========
	if (!BK.ScreenChange) { oled_clear_buffer(); }

	oled_draw_h_line(86, 21, 42);
	oled_draw_h_line(86, 43, 42);
	oled_draw_v_line(85, 0, 64);

	// Левые 2/3 экрана — иконка состояния + результаты
	if (Mode == 0) {
		oled_draw_xbmp(20, 26, STOP_bits, STOP_width, STOP_height);
	} else if (Mode == 1) {
		oled_draw_xbmp(13, 26, READY_bits, READY_width, READY_height);
	} else if (Mode == 4) {
		oled_draw_xbmp(19, 26, FAIL_bits, FAIL_width, FAIL_height);
	} else {
		// Результаты
		oled_set_font(u8g2_font_helvB08_tr);
		char buf[8];
		uint8_t n;

		if (A30) {
			str_left(4, 6, "0-30", 4);
			n = fmt_1dec(buf, A30 / 100, 5);
			str_right(80, 6, buf, n);
		} else if (StartSpeed == 60) {
			str_left(4, 6, "0-30", 4);
			str_right(80, 6, "  ---", 5);
		}

		if (A60) {
			str_left(4, 26, "0-60", 4);
			n = fmt_1dec(buf, A60 / 100, 5);
			str_right(80, 26, buf, n);
		} else if (StartSpeed == 60) {
			str_left(4, 26, "0-60", 4);
			str_right(80, 26, "  ---", 5);
		}

		if (A100) {
			if (StartSpeed == 60) {
				str_left(4, 46, "60-100", 6);
			} else {
				str_left(4, 46, "0-100", 5);
			}
			n = fmt_1dec(buf, A100 / 100, 5);
			str_right(80, 46, buf, n);
		}
	}

	// Правая колонка — текущие параметры
	draw_speed_f(86, 0);
	draw_map_f(86, 22);
	draw_water_temp_f(86, 44);

	//draw_error_box();
	oled_send_buffer();
	/*Как это работает:
	При входе на экран Mode = 0: если машина стоит (Speed ≈ 0) → замер 0-100, если едет → 60-100.
	Mode = 1 — ждём начала движения.
	Mode = 2 / 12 — идёт замер, ловим моменты 30, 60, 100 км/ч.
	Mode = 3 — успех, показываем результаты.
	Mode = 4 — провал (>65 сек на замер, как в оригинале).*/
}

// Экран ошибок CE
void draw_lcd_ce_errors() {
	if (!BK.ScreenChange) {oled_clear_buffer();}
	draw_ce_errors();
	//draw_error_box();
	oled_send_buffer();
}

void draw_lcd_no_signal() {
	oled_clear_buffer();
	draw_no_signal();
	oled_send_buffer();
}

// Анимация смены экранов
void draw_screen_change() {
	#ifdef ANIMATION_ENABLE
		static uint8_t y = 1;
		switch (BK.ScreenChange) {
			case 1:
				if (BK.ScreenMode == 3) {BK.ScreenMode = 0;}
				else {BK.ScreenMode += 1;}
				y = 1;
				BK.ScreenChange = 2;
				break;
			case -1:
				if (!BK.ScreenMode) {BK.ScreenMode = 3;}
				else {BK.ScreenMode -= 1;}
				y = 1;
				BK.ScreenChange = -2;
				break;
		}

		if (BK.ScreenChange > 0) {
			oled_set_clip_window(0, 0, 127, y);
			oled_draw_box(0, 0, 128, y, 2);
			oled_draw_h_line(0, y, 127);
		}
		else {
			oled_set_clip_window(0, 63 - y, 127, 63);
			oled_draw_box(0, 63 - y, 128, y + 1, 2);
			oled_draw_h_line(0, 63 - y, 128);
		}
		
		switch (BK.ScreenMode) {
			case 0:		// Основной экран.
				draw_lcd_main();
				break;
			case 1:		// Второй экран.
				draw_lcd_second();
				break;
			case 2:		// Экран замера разгона.
				draw_lcd_acceleration();
				break;
			case 3:		// Ошибки CE.
				draw_lcd_ce_errors();
				break;
		}
		y += ANIMATION_SPEED;
		if (y >= 63) {
			oled_disable_clip_window();
			BK.ScreenChange = 0;
			return;
		}
	#else
		BK.ScreenChange = 0;
	#endif
}

void draw_finish() {
	if (!BK.ScreenChange) {oled_clear_buffer();}
	draw_statistics();
	oled_send_buffer();
}

// ---------------------------------------------------------
// Экран тарировки топливного бака.
// ---------------------------------------------------------
void draw_fuel_tank_calibration(void) {
	if (!BK.ScreenChange) { oled_clear_buffer(); }
	oled_set_font(u8g2_font_helvB08_tr);

	char buf[10];
	uint8_t n;

	if (BK.FuelTankCalState == 0) {
		// Стартовый экран (надписи через равные интервалы)
		str_left(7,  0, "CALIBRATION TANK", 16);
		str_left(26, 28, "UP TO START", 11);
		str_left(25, 56, "LEFT TO EXIT", 12);
	}
	else if (BK.FuelTankCalState >= 1 && BK.FuelTankCalState <= TANK_CAL_POINTS) {
		// Шаг калибровки: 1 = 0 л, 41 = 40 л
		uint16_t liters = BK.FuelTankCalState - 1;

		// Строка 1 — заголовок (вплотную к верху экрана)
		str_left(0, 0, "CALIBRATION TANK", 16);

		// Строка 2 — литры + сырой АЦП
		n = fmt_s(buf, (int16_t)liters, 2);
		str_left(4, 11, buf, n);
		str_left(20, 11, "L", 1);

		uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);
		n = fmt_s(buf, (int16_t)adc, 4);
		str_left(56, 11, "ADC", 3);
		str_left(88, 11, buf, n);

		// Строка 3 — счётчик шага
		str_left(4, 22, "STEP", 4);
		n = fmt_s(buf, (int16_t)BK.FuelTankCalState, 2);
		str_left(38, 22, buf, n);
		str_left(56, 22, "OF 41", 5);

		// Строки 4-5 — подсказки (шрифт содержит только ЗАГЛАВНЫЕ A-Z)
		str_left(0, 33, "UP=SAVE DOWN=BACK", 17);
		str_left(0, 44, "LEFT=EXIT", 9);

		// Прогресс-бар — во всю ширину, в самом низу, без отступа
		oled_draw_frame(0, 56, 128, 8);
		uint8_t fill = (uint8_t)((uint32_t)BK.FuelTankCalState * 124 / TANK_CAL_POINTS);
		if (fill > 0) { oled_draw_box(2, 58, fill, 4, 0); }
	}
	else if (BK.FuelTankCalState > TANK_CAL_POINTS) {
		// Финиш (надписи через равные интервалы)
		str_left(9,  0, "CONGRATULATIONS", 15);
		str_left(11, 28, "TANK CALIBRATED", 15);
		str_left(12, 56, "UP OR DOWN EXIT", 15);
	}

	oled_send_buffer();
}

// ---------------------------------------------------------
// Экран калибровки датчика давления масла.
// ---------------------------------------------------------
void draw_oil_pressure_calibration(void) {
	if (!BK.ScreenChange) { oled_clear_buffer(); }
	oled_set_font(u8g2_font_helvB08_tr);

	char buf[10];
	uint8_t n;

	if (BK.OilPressureCalState == 0) {
		// Стартовый экран (надписи через равные интервалы)
		str_left(0,  0, "PRESSURE SENSOR OIL", 19);
		str_left(26, 28, "UP TO START", 11);
		str_left(25, 56, "LEFT TO EXIT", 12);
	}
	else if (BK.OilPressureCalState >= 1 && BK.OilPressureCalState <= OIL_CAL_POINTS) {
		uint8_t pressure = BK.OilPressureCalState - 1;

		// Строка 1 — заголовок (вплотную к верху экрана)
		str_left(0, 0, "PRESSURE SENSOR OIL", 19);

		// Строка 2 — давление + сырой АЦП
		n = fmt_s(buf, pressure, 1);
		str_left(4, 11, buf, n);
		str_left(12, 11, "KGF CM2", 7);

		uint16_t adc = read_ADC_avg(ADC_OIL_CHANNEL);
		n = fmt_s(buf, (int16_t)adc, 4);
		str_left(72, 11, "ADC", 3);
		str_left(104, 11, buf, n);

		// Строка 3 — счётчик шага
		str_left(4, 22, "STEP", 4);
		n = fmt_s(buf, (int16_t)BK.OilPressureCalState, 1);
		str_left(38, 22, buf, n);
		str_left(52, 22, "OF 7", 4);

		// Строки 4-5 — подсказки (шрифт содержит только ЗАГЛАВНЫЕ A-Z)
		str_left(0, 33, "UP=SAVE DOWN=BACK", 17);
		str_left(0, 44, "LEFT=EXIT", 9);

		// Прогресс-бар — во всю ширину, в самом низу, без отступа
		oled_draw_frame(0, 56, 128, 8);
		uint8_t fill = (uint8_t)((uint32_t)BK.OilPressureCalState * 124 / OIL_CAL_POINTS);
		if (fill > 0) { oled_draw_box(2, 58, fill, 4, 0); }
	}
	else if (BK.OilPressureCalState > OIL_CAL_POINTS) {
		// Финиш (надписи через равные интервалы)
		str_left(9,  0, "CONGRATULATIONS", 15);
		str_left(5,  28, "SENSOR CALIBRATED", 17);
		str_left(12, 56, "UP OR DOWN EXIT", 15);
	}

	oled_send_buffer();
}

#ifdef DEBUG_MODE
// Байт → две HEX-цифры + '\0'.
static void i2c_hex2(char* p, uint8_t v) {
	const char* h = "0123456789ABCDEF";
	p[0] = h[(v >> 4) & 0x0F];
	p[1] = h[v & 0x0F];
	p[2] = 0;
}

// --- Экран I²C-диагностики (DEBUG) ---
// Показывает: уровни линий в покое, тест пинов (DR), сырые коды TWSR
// при обращении к 0x68 (ST/AD), чтение регистра 0x00 (R0) и список
// найденных на шине устройств (FND).
static void draw_i2c_scan(const I2C_ScanResult* res, const I2C_ProbeReport* pr) {
	oled_clear_buffer();
	oled_set_font(u8g2_font_helvB08_tr);
	str_left(6, 0, "I2C DIAG", 8);

	char s[28];
	char h[3];

	// ID: уровни в покое (SCL,SDA);  DR: пин тянет линию в 0 (SCL,SDA);
	// EP: есть ли ВНЕШНЯЯ подтяжка на линии (SCL,SDA) — без внутренней.
	s[0]='I'; s[1]='D'; s[2]=':';
	s[3]=(res->idle & 0x01)?'1':'0';
	s[4]=(res->idle & 0x02)?'1':'0';
	s[5]=' '; s[6]='D'; s[7]='R'; s[8]=':';
	s[9] = pr->scl_drive_ok ? '1':'0';
	s[10]= pr->sda_drive_ok ? '1':'0';
	s[11]=' '; s[12]='E'; s[13]='P'; s[14]=':';
	s[15]= pr->scl_ext ? '1':'0';
	s[16]= pr->sda_ext ? '1':'0';
	s[17]=0;
	str_left(6, 10, s, 17);

	// ST: TWSR после START (ждём 08);  AD: TWSR после SLA+W 0x68 (ждём 18).
	i2c_hex2(h, pr->start_status);
	s[0]='S'; s[1]='T'; s[2]=':'; s[3]=h[0]; s[4]=h[1];
	s[5]=' '; s[6]='A'; s[7]='D'; s[8]=':'; s[9]=h[0]; s[10]=h[1];
	i2c_hex2(h, pr->addr_status);
	s[9]=h[0]; s[10]=h[1]; s[11]=0;
	str_left(6, 21, s, 11);

	// R0: регистр 0x00 DS3231;  RD: признак полного чтения (1 = ок).
	i2c_hex2(h, pr->reg0);
	s[0]='R'; s[1]='0'; s[2]=':'; s[3]=h[0]; s[4]=h[1];
	s[5]=' '; s[6]='R'; s[7]='D'; s[8]=':'; s[9]= pr->read_ok ? '1':'0'; s[10]=0;
	str_left(6, 32, s, 10);

	// FND: список адресов, ответивших ACK.
	uint8_t cnt = 0;
	for (uint8_t a = 1; a < 128; a++)
		if (res->found[a >> 3] & (uint8_t)(1 << (a & 7))) cnt++;

	s[0]='F'; s[1]='N'; s[2]='D'; s[3]=':'; s[4]=' ';
	if (cnt == 0) {
		s[5]='N'; s[6]='O'; s[7]='N'; s[8]='E'; s[9]=0;
		str_left(6, 43, s, 9);
	} else {
		uint8_t n = 5;
		for (uint8_t a = 1; a < 128 && n < 24; a++) {
			if (res->found[a >> 3] & (uint8_t)(1 << (a & 7))) {
				const char* hd = "0123456789ABCDEF";
				s[n++]='0'; s[n++]='x';
				s[n++]=hd[(a >> 4) & 0x0F]; s[n++]=hd[a & 0x0F]; s[n++]=' ';
			}
		}
		s[n]=0;
		str_left(6, 43, s, n);
	}

	str_left(6, 54, "HOLD DN=RESCAN", 14);
}
#endif

void draw_time_set(void) {
	if (!BK.ScreenChange) { oled_clear_buffer(); }
	oled_set_font(u8g2_font_helvB08_tr);

#ifdef DEBUG_MODE
	// --- I²C-СКАНЕР (отладка): удерживай кнопку "Вниз" на этом экране ---
	{
		static uint8_t scanning = 0;
		static I2C_ScanResult scan_res;
		static I2C_ProbeReport probe_res;

		if (!PIN_READ(BUTTON_DOWN_PIN)) {   // кнопка "Вниз" удержана (LOW)
			if (!scanning) {
				i2c_scan(&scan_res);        // один проход по адресам 1..127
				i2c_probe(&probe_res);      // сырые коды TWSR по 0x68 + тест пинов
				scanning = 1;
			}
			draw_i2c_scan(&scan_res, &probe_res);
			oled_send_buffer();
			return;
		}
		scanning = 0;                       // отпустили — обычный экран
	}
#endif

	RTC_Time now = {0, 0, 0};
	uint8_t rtc_ok = rtc_get_time(&now);   // 0 = DS3231 не отвечает по I2C

	char buf[8];
	uint8_t n;

	if (BK.TimeSetState == 0) {
		// Показ времени (не редактирование)
		str_left(6, 3,  "SETTING TIME", 12);
		str_left(6, 15, "UP LONG  START", 14);
		str_left(6, 54, "LEFT   EXIT", 11);

		// Текущее время
		oled_set_font(u8g2_font_helvB12_tn);
		if (rtc_ok) {
			n = fmt_s(buf, now.hour, 2);
			str_left(40, 26, buf, n);
			n = fmt_s(buf, now.minute, 2);
			str_left(70, 26, buf, n);

			// Точка мигает
			static uint8_t blink = 0;
			blink ^= 1;
			if (blink) { str_left(62, 26, ":", 1);}
		} else {
			// DS3231 не ответил — НЕ рисуем мусор из неинициализированной памяти
			str_left(40, 26, "--", 2);
			str_left(62, 26, ":", 1);
			str_left(70, 26, "--", 2);
			oled_set_font(u8g2_font_helvB08_tr);
			str_left(6, 42, "NO RTC (I2C ERR)", 16);
		}
	}
	else if (BK.TimeSetState == 1) {
		// Установка часов
		oled_set_font(u8g2_font_helvB08_tr);
		str_left(6, 3, "SET HOURS", 9);
		str_left(6, 15, "UP/DOWN_CHANGE", 15);
		str_left(6, 42, "RIGHT  NEXT", 11);
		str_left(6, 54, "LEFT  CANCEL", 12);

		oled_set_font(u8g2_font_helvB12_tn);
		n = fmt_s(buf, now.minute, 2);
		str_left(70, 26, buf, n);

		// Часы мигают
		static uint8_t blink = 0;
		blink ^= 1;
		if (blink) {
			n = fmt_s(buf, BK.HoursBox, 2);
			str_left(40, 26, buf, n);
		}
	}
	else if (BK.TimeSetState == 2) {
		// Установка минут
		oled_set_font(u8g2_font_helvB08_tr);
		str_left(6, 3, "SET MINUTES", 11);
		str_left(6, 15, "UP/DOWN  CHANGE", 15);
		str_left(6, 42, "RIGHT  SAVE", 11);
		str_left(6, 54, "LEFT  BACK", 10);

		oled_set_font(u8g2_font_helvB12_tn);
		n = fmt_s(buf, now.hour, 2);
		str_left(40, 26, buf, n);
		str_left(62, 26, ":", 1);

		static uint8_t blink = 0;
		blink ^= 1;
		if (blink) {
			n = fmt_s(buf, BK.MinuteBox, 2);
			str_left(70, 26, buf, n);
		}
	}

	oled_send_buffer();
}

void draw_tm1637(void) {
	int32_t value = 0;
	uint8_t dots = 0;

	switch (BK.TM1637DataType) {
		case 0: { // Обороты
			int16_t rpm = build_int(1);
			if (rpm < 0) rpm = 0;
			if (rpm > 9999) rpm = 9999;
			value = rpm;
			break;
		}
		case 1: { // EGT (÷10)
			int16_t egt = build_int(77) / 4;
			if (egt < 0) egt = 0;
			if (egt > 9999) egt = 9999;
			value = egt;
			break;
		}
		case 2: { // AFR ×10
			int16_t afr_x128 = build_int(62);
			int32_t afr_x10 = ((int32_t)afr_x128 * 10L) / 128L;
			if (afr_x10 < 0)   afr_x10 = 0;
			if (afr_x10 > 9999) afr_x10 = 9999;
			value = afr_x10;
			dots = 0x02;        // точка на 2-й цифре
			break;
		}
		case 3: { // Загрузка форсунок %
			value = get_byte(81) / 2;
			break;
		}
		case 4: { // MAP
			int16_t map = build_int(3) / 64;
			if (map < 0) map = 0;
			if (map > 999) map = 999;
			value = map;
			break;
		}
		case 5: { // Скорость
			value = (int32_t)((build_speed(29) + 5) / 10);   // из десятых в целые км/ч
			break;
		}
		case 6: { // Часы
			RTC_Time now;
			if (rtc_get_time(&now)) {
				static uint8_t colon = 0;
				colon ^= 1;
				tm1637_show_time(now.hour, now.minute, colon);
				return;
			}
			value = 0;
			break;
		}
		case 7: { // Топливо (литры)
			uint16_t fuel = sensors_get_fuel_liters();   // десятые доли литра
			if (fuel > 9990) fuel = 9990;
			value = (int32_t)((fuel + 5) / 10);
			break;
		}
		case 8: { // Температура ОЖ
			int16_t t = build_int(7) / 4;
			value = t;
			break;
		}
	}

	tm1637_show_number(value, dots);
		// Надпись P.R.M. на приборке: горит только в режиме оборотов
	if (BK.TM1637DataType == 0) {
		SET_PIN_LOW(PWM_LABEL_PIN);   // LOW = ON (включаем подсветку надписи)
	} else {
		SET_PIN_HIGH(PWM_LABEL_PIN);  // HIGH = OFF (выключаем)
	}

}

void draw_tm1637_settings(void) {
	if (!BK.ScreenChange) { oled_clear_buffer(); }
	oled_set_font(u8g2_font_helvB08_tr);

	str_left(12, 8, "TM1637  MODE", 12);

	const char* names[] = {
		"RPM", "EGT", "AFR", "INJ", "MAP", "SPEED", "CLOCK", "FUEL", "TEMP"
	};
	uint8_t idx = BK.TM1637DataType;
	if (idx > 8) idx = 0;

	str_left(40, 30, names[idx], strlen(names[idx]));

	str_left(6, 50, "UP  DOWN    SELECT", 18);
	oled_send_buffer();
}

void draw_menu_settings(void) {
	if (!BK.ScreenChange) { oled_clear_buffer(); }

	oled_set_font(u8g2_font_helvB08_tr);
	str_left(10, 2, "SYSTEM SETTINGS", 15);
	oled_draw_h_line(0, 12, 128);

	char buf[10];
	uint8_t n;

	// 0 - Speed Limit
	oled_set_font(u8g2_font_helvB08_tr);
	str_left(8, 16, "SPEED LIMIT", 11);
	n = fmt_s(buf, BK.SPEED_CHIME_LIMIT, 3);
	str_right(124, 16, buf, n);
	

	// 1 - Brightness (показываем день или ночь в зависимости от света)
	uint8_t light = read_ADC_avg(ADC_PHOTO_CHANNEL) >> 2;
	uint8_t idx = (light < 128) ? 1 : 0; // Темно → [1], Светло → [0]
	
	if (BK.SettingsCursor == 1) {
		// Если мы на этом пункте, показываем, ЧТО редактируем
		if (idx == 1) {
			str_left(8, 28, "NIGHT LIMIT", 11);
		} else {
			str_left(8, 28, "DAY LIMIT  ", 11);
		}
		n = fmt_s(buf, BK.BrightLCD[idx], 3);
	} else {
		// Если курсор на другом пункте, показываем текущую вычисленную яркость
		str_left(8, 28, "BRIGHTNESS ", 11);
		n = fmt_s(buf, BK.BrightLCD[2], 3);
	}
	str_right(124, 28, buf, n);

	// 2 - Engine Hours
	str_left(8, 40, "ENGINE HRS ", 11);
	n = fmt_s(buf, (int16_t)(BK.EngineHours / 3600UL), 5); // в часах (хранится в секундах)
	str_right(124, 40, buf, n);

	// 3 - Oil Change
	str_left(8, 52, "OIL CHANGE ", 11);
	n = fmt_s(buf, (int16_t)(BK.OilChangeHours / 3600UL), 5); // в часах (хранится в секундах)
	str_right(124, 52, buf, n);

	    // Цветной курсор (зелёный, RGB565: 0x07E0)
    uint8_t y = 16 + (BK.SettingsCursor * 12);
	color_box(0, y, 6, 8, COLOR_RED);
	oled_send_buffer();
}

// Экран критической ошибки давления масла
void draw_oil_alarm_screen(void) {
    oled_clear_buffer();

    // 1. БОЛЬШАЯ ПИКТОГРАММА (верхняя часть экрана)
	oled_draw_xbmp(19, 16, OIL_bits, OIL_width, OIL_height);

    oled_send_buffer();
}

void draw_handbrake_alarm_screen(void) {
    oled_clear_buffer();
    
    // Вставь сюда свою пиктограмму ручника (нарисуй в Paint и сконвертируй)
    oled_draw_xbmp(24, 1, P_bits, P_width, P_height);
	
    oled_send_buffer();
}