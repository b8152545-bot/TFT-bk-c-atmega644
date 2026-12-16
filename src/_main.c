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
#include <stdint.h>				// Коротние название int.
#include <avr/io.h>				// Названия регистров и номера бит.
#include <avr/interrupt.h>		// Прерывания.
#include <avr/wdt.h>			// Сторожевой собак.
#include <avr/eeprom.h>

#include "timers.h"				// Таймеры.
#include "macros.h"				// Макросы.
#include "pinout.h"				// Начначение выводов контроллера.

#include "i2c.h"				// I2C (TWI).
#include "oled.h"				// OLED дисплей.
#include "display.h"			// Экраны БК.

#include "uart.h"				// UART.
#include "bkdata.h"				// Структура с данными.
#include "configuration.h"		// Настройки.
#include "dadm.h"				// Датчик аварийного давления масла.
#include "eeprom.h"				// Чтение и запись EEPROM.
#include "fonts.h"           	// ← ДОБАВИТЬ: u8g2_font_helvB10_tn
#include "functions.h"			// Вспомогательные функции.
#include "buttons.h"			// Кнопки.
#include "adc.h"
#include "power.h"
#include "rtc.h"
#include "tm1637.h"
#include "ds18b20.h"
#include <util/delay.h>       // ← ДОБАВИТЬ: _delay_ms / _delay_us
#include "dadm.h"
#include "sensors.h"

// --- Активна ли критическая авария (давление масла и/или ручник на скорости) ---
// OilPressureAlarm существует только при заданном INT_OIL_PIN.
#ifdef INT_OIL_PIN
	#define CRITICAL_ALARM_ACTIVE()  (OilPressureAlarm || BK.HandbrakeAlarm)
#else
	#define CRITICAL_ALARM_ACTIVE()  (BK.HandbrakeAlarm)
#endif




// Основной счетчик времени,
// увеличивается по прерыванию на единицу каждую 1мс.
volatile uint8_t MainTimer = 0;

// Счетчики времени.
uint16_t LCDTimer      = 0;
int16_t  AlarmBoxTimer = 0;
uint16_t ButtonsTimer  = 0;
uint16_t RideTimerMs   = 0;
uint8_t  FuelTimer     = 0;
uint16_t BrightTimer   = 0;   // NEW
uint16_t ChimeTimer    = 0;   // NEW
uint8_t AlarmFlashState = 0;
uint16_t BtnActionTimer = 0;   // для button_action()
volatile uint16_t DataLossTimer = 0;


// Прототипы локальных функций.
static void setup();
static void power_on();
static void loop();
static void timers_loop();

#ifdef DEBUG_MODE
	static void debug_mode();
	static void debug_pwm_panel_test(uint16_t dt);

	// =====================================================================
	//  ТЕСТ: ШИМ подсветки приборной панели (PD5 / OC1A).
	//  Каждые PWM_TEST_PERIOD_MS переключает OCR1A между A и B.
	//  Нужен, чтобы проверить драйвер подсветки (сейчас NPN, пробуем PNP «по плюсу»).
	//
	//  Timer1 = Fast PWM 8-bit, неинвертированный (COM1A1), OCR1A = 0..255:
	//      0   → 0 %   (выход OC1A почти всегда LOW)
	//      255 → 100 % (выход OC1A почти всегда HIGH)
	//  Что ярче — зависит от драйвера:
	//      NPN (как сейчас):      255 = ВЫКЛ,  0 = максимум;
	//      PNP («по плюсу»):      255 = максимум, 0 = ВЫКЛ.
	//  Если направление не то — просто поменяй местами PWM_TEST_LEVEL_A/B.
	// =====================================================================
	#define PWM_TEST_PERIOD_MS   1000   // период смены уровня, мс
	#define PWM_TEST_LEVEL_A     0     // OCR1A (0..255)
	#define PWM_TEST_LEVEL_B     255   // OCR1A (0..255)
#endif

int main() {
	setup();
	while(1) {
		loop();
	}
	return 0;
}

// Инициализация при включении 
static void setup() {
	// Включаем сторожевой таймер (WDT) сразу: если прошивка где-то «встанет»,
	// плата сама перезагрузится, а не зависнет намертво.
	// Время 2 с выбрано с запасом: самая долгая операция на старте —
	// запись дефолтных таблиц в EEPROM (~0.7 с). Все длинные циклы
	// (заливка TFT, ожидание данных SECU, запись EEPROM) вызывают wdt_reset().
	MCUSR = 0;                 // сбросить флаги причины ресета
	wdt_enable(WDTO_2S);
	wdt_reset();
	cli();

	MCUCR |= (1 << JTD);
	MCUCR |= (1 << JTD);      // отключаем JTAG (если фьюз не прошит)
		// --- СНАЧАЛА НАСТРАИВАЕМ ПИН СВЕТОДИОДА ---
	/*SET_PIN_MODE_OUTPUT(LED_PIN);
	SET_PIN_LOW(LED_PIN);

	// --- ТЕСТОВАЯ ОЧИСТКА EEPROM ---
	for (uint16_t i = 0; i <= E2END; i++) {
		eeprom_update_byte((uint8_t*)i, 0);
	}
	
	// Мигаем светодиодом 5 раз
	for(uint8_t i=0; i<5; i++) {
		SET_PIN_HIGH(LED_PIN);
		_delay_ms(200);
		SET_PIN_LOW(LED_PIN);
		_delay_ms(200);
	}
	
	// Уходим в бесконечный цикл
	while(1) { wdt_reset(); }*/
	timers_init();
	buzzer_set_freq(2000);
	i2c_init();
	uart_init();
#ifdef DEBUG_MODE
    // RX-пин на pull-up: при отключённом SECU — не ловит шум
    // (на ATmega644 RX = PD0; проверь свой pinout)
    DDRD  &= ~(1 << PD0);
    PORTD |=  (1 << PD0);
#endif
	rtc_init();
	tm1637_init();
	ds18b20_init();
	sei();
	adc_init();
	oled_init(0, 6);   // 1 подсветка; auto-bright подхватит дальше

	
	// --- Питание ---
	SET_PIN_MODE_OUTPUT(POWER_RELAY_PIN);
	SET_PIN_LOW(POWER_RELAY_PIN);           // удерживаем питание (active LOW)

	// Сразу прижимаем PD6 (TFT подсветка) к LOW = OFF
	SET_PIN_LOW(TFT_LED_PIN);			// LOW (безопасное значение для прямой логики)
	SET_PIN_MODE_OUTPUT(TFT_LED_PIN);	// теперь выход, PD6 = LOW = OFF

	// === 1. СНАЧАЛА безопасные значения в регистрах ТАЙМЕРОВ ===
	OCR1A = 255;   // приборка OFF (инверсная)
	OCR2B = 0;     // TFT OFF (прямая)
	
	// === 2. PORT для цифровых и pull-up для таймерных пинов ===
	SET_PIN_HIGH(PWM_ARROW_PIN);	// Стрелки OFF (HIGH = OFF, цифровой)
	SET_PIN_HIGH(PWM_PANEL_PIN);	// Приборка: pull-up (пока вход, безопасно)
	SET_PIN_HIGH(PWM_LABEL_PIN);	// P.R.M. OFF (HIGH = OFF, цифровой)

	// === 3. ТЕПЕРЬ включаем выходы — все в безопасном состоянии ===
	SET_PIN_MODE_OUTPUT(PWM_ARROW_PIN);
	SET_PIN_MODE_OUTPUT(PWM_PANEL_PIN);
	SET_PIN_MODE_OUTPUT(PWM_LABEL_PIN);

	// --- Зажигание ---
	SET_PIN_MODE_INPUT(INT_IGN_PIN);
	SET_PIN_HIGH(INT_IGN_PIN);              // pull-up

	// --- Ручник ---
	#ifdef INT_HAND_BRAKE
		SET_PIN_MODE_INPUT(INT_HAND_BRAKE);
		// SET_PIN_LOW(INT_HAND_BRAKE);  // -- если не притягивать, 
		// то вход будет свободен, на входе уже есть внешняя подтяжка.
	#endif

	// --- Buzzer ---
	#ifdef BUZZER_PIN
		SET_PIN_MODE_OUTPUT(BUZZER_PIN);
		SET_PIN_HIGH(BUZZER_PIN);           // OFF (инверсный драйвер)
	#endif

	// --- ДАДМ ---
	#ifdef INT_OIL_PIN
		SET_PIN_MODE_INPUT(INT_OIL_PIN);
		SET_PIN_LOW(INT_OIL_PIN);
		test_oil_pressure(0);
	#endif

	buttons_init();

	#ifdef DEBUG_MODE
		debug_mode();
	#endif

		// --- Очистка EEPROM ---
	#ifdef EEPROM_CLEAR_ON_START
		// ATmega644 имеет 2 КБ EEPROM (индексы от 0 до 2047, то есть E2END)
		for (uint16_t i = 0; i <= E2END; i++) {
			eeprom_update_byte((uint8_t*)i, 0);
			if ((i & 0x1F) == 0) wdt_reset();   // питаем WDT: запись 2КБ долгая
		}
	#endif
	
		// --- ЗАПИСЬ ТАРИРОВОК В EEPROM (ТОПЛИВО И МАСЛО) ---
	#if defined(SAVE_EEPROM_FUEL) || defined(SAVE_EEPROM_OIL)
		
		#ifdef SAVE_EEPROM_FUEL
			array_save_tank();
		#endif
		
		#ifdef SAVE_EEPROM_OIL
			array_save_oil();
		#endif
		
		// Мигаем бузером, сигнализируя об успешной записи
		while (1) {
			wdt_reset();
			_delay_ms(100);
			buzzer_set_freq(0);
			_delay_ms(100);
			buzzer_set_freq(2000);
		}
	#endif

	read_eeprom();
	power_on();


}

static void power_on() {
	// 1. Стрелки ВКЛ (LOW = ON)
	SET_PIN_LOW(PWM_ARROW_PIN);

	// 2. Панель ВЫКЛ на время заставки
	OCR1A = 255;   // HIGH = приборка ВЫКЛ пока идёт заставка

	// 3. Вычисляем целевую яркость по фоторезистору
	#ifdef AUTO_BRIGHT_ENABLE
		BK.BrightLCD[2] = calc_target_bright();   // <--- ВОТ ТАК
	#else
		BK.BrightLCD[2] = BK.BrightLCD[BK.BrightMode];
	#endif

	// === ФИКС: блокируем автояркость на 3 секунды во время старта ===
	//BK.BrightManualTimer = 30; 

	// 4. Заставка (TFT и TM1637 плавно до BK.BrightLCD[2])
	draw_init();

	// 5. После заставки — плавно включаем панель
	// Считаем правильную финальную скважность (так же, как в apply_brightness)
	uint32_t x = BK.BrightLCD[2];   
	x = (x * x) / 255;  
	uint8_t target_pwm = 255 - (x * (255 - 30)) / 255;

	for (uint8_t i = 0; i <= 30; i++) {
		int16_t v = 255 - ((int16_t)(255 - target_pwm) * i / 30);
		if (v < target_pwm) v = target_pwm;
		OCR1A = (uint8_t)v;
		_delay_ms(20);
		wdt_reset();
	}
	OCR1A = target_pwm;

	// 6. Ждём первый пакет от SECU
	while (DataStatus != 2) {
		timers_loop();
		if (LCDTimer >= 2000) {
			LCDTimer = 1000;
			draw_lcd_no_signal();
		}
	}
}

// Основной цикл
static void loop() {
    timers_loop();

	#ifdef DEBUG_MODE
        debug_mode();
		DataLossTimer = 0; // <--- СБРАСЫВАЕМ ТАЙМЕР В РЕЖИМЕ ОТЛАДКИ
    #endif

    // === ПРОВЕРКА ПОТЕРИ СВЯЗИ С SECU (3 секунды) ===
	if (DataLossTimer >= 3000 && !NoSignalScreenShown) {

		NoSignalScreenShown = 1;

		BK.ScreenChange = 0;
		LCDTimer = 0;

		draw_lcd_no_signal();
	}

    // Если связи нет — не даем рисовать экраны с данными, только кнопки
    if (DataLossTimer >= 3000) {
        // Разрешаем работать кнопкам, но блокируем отрисовку данных
        if (BtnActionTimer >= 30) {
            BtnActionTimer = 0;
            buttons_clear();
        }
        return; // Выходим, старые данные не рисуем
    }

    // ==========================================================
    // 1. КНОПКИ — раз в 30 мс, НЕЗАВИСИМО от экрана и DataStatus
    // ==========================================================
    if (BtnActionTimer >= 30) {
        BtnActionTimer = 0;

        // Реакцию на кнопки выполняем только когда экран "устоялся"
        if (!BK.ScreenChange) {
			// === ФИКС: пищим при нажатии любой кнопки ===
            if (ButtonState[0] == 201 || ButtonState[1] == 201 || 
                ButtonState[2] == 201 || ButtonState[3] == 201) {
                if (!CRITICAL_ALARM_ACTIVE()) beep_short();
            }

            button_action();
        }
        // Очистка событий — всегда, чтобы состояния не залипали
        buttons_clear();
    }

    // ==========================================================
    // 2. АНИМАЦИЯ ПЕРЕХОДА (если идёт)
    // ==========================================================
    if (BK.ScreenChange) {
        if (LCDTimer >= 10 && oled_ready()) {
            LCDTimer = 0;
            draw_screen_change();
        }
        return;
    }

    // ==========================================================
    // 3. ОСНОВНАЯ ОТРИСОВКА — 3 Гц (333 мс)
    // ==========================================================
    if (DataStatus == 2) {

        check_ce_errors();
        BK.DistRide = build_distance(31);

        if (LCDTimer >= 250) {          // ← БЫЛО 100, СТАЛО 333
            LCDTimer = 0;

                        // === ПРОВЕРКА АВАРИИ ДДМ ===
            if (OilPressureAlarm) {
                draw_oil_alarm_screen();
            } else if (BK.HandbrakeAlarm) {
                draw_handbrake_alarm_screen(); // Наш новый экран
            } else {
                // В обычном режиме — работают твои экраны
                switch (BK.ScreenMode) {
                    case 0: draw_lcd_main();            break;
                    case 1: draw_lcd_second();          break;
                    case 2: lcd_acceleration();         break;
                    case 3: draw_lcd_ce_errors();       break;
                    case 4: draw_time_set();            break;
                    case 5: draw_tm1637_settings();     break;
                    case 6: draw_menu_settings();       break;
                    case 7: draw_fuel_tank_calibration(); break;
                    case 8: draw_oil_pressure_calibration(); break;
                }
            }

            draw_tm1637();
			//tm1637_show_number(OCR1A, 0);  // <--- ВРЕМЕННО ВЫВОДИМ OCR1A
        	//PIN_TOGGLE(ARROW_PIN);	// мигает светодиод на плате
		
        }
    }
}

static void timers_loop() {
	wdt_reset();

	static uint16_t TempTimer = 0;
	uint8_t TimerAdd = 0;
	cli();
		TimerAdd = MainTimer;
		MainTimer = 0;
	sei();

	#ifdef INT_OIL_PIN
		test_oil_pressure(1);
		update_oil_alarm(TimerAdd); // <--- ДОБАВИТЬ ВОТ СЮДА
	#endif

	if (TimerAdd) {
		LCDTimer      += TimerAdd;
		ButtonsTimer  += TimerAdd;
		RideTimerMs   += TimerAdd;
		FuelTimer     += TimerAdd;
		ChimeTimer    += TimerAdd;
		BrightTimer   += TimerAdd;
		TempTimer     += TimerAdd;
		BtnActionTimer += TimerAdd;

		// Генератор мигания ALARM: переключение каждые 250 мс
		static uint16_t AlarmFlashTimer = 0;

		AlarmFlashTimer += TimerAdd;

		while (AlarmFlashTimer >= 250) {
			AlarmFlashTimer -= 250;
			AlarmFlashState ^= 1;
		}

		if (RideTimerMs >= 1000) {
			BK.RideTimer++;
			// Моточасы и масло — только на работающем двигателе
			if (build_int(1) > 500) { 
				BK.EngineHours++; 
				BK.OilChangeHours++;
			}
			RideTimerMs -= 1000;
		}

		// === ЗАЩИТА РУЧНИКА ОТ ДРЕБЕЗГА ===
		static uint16_t HandbrakeTimer = 0;
		
		if (PIN_READ(INT_HAND_BRAKE) && build_speed(29) > 30) {   // > 3.0 км/ч
			if (HandbrakeTimer < 3000) {
				HandbrakeTimer += TimerAdd; // Накапливаем время
			}
			if (HandbrakeTimer >= 3000) {
				BK.HandbrakeAlarm = 1; // 3 секунды прошло — АВАРИЯ!
			}
		} else {
			// Если условие пропало (кочка, сбой скорости) — снижаем таймер
			// ПРОПОРЦИОНАЛЬНО времени, а не −100 за каждый вызов.
			// (−100 за ~1 мс обнуляло 3-секундный счётчик при малейшем сбое.)
			if (HandbrakeTimer > TimerAdd) HandbrakeTimer -= TimerAdd;
			else HandbrakeTimer = 0;
			// Сбрасываем алярм, только если таймер реально упал
			if (HandbrakeTimer == 0) {
				BK.HandbrakeAlarm = 0;
			}
		}

		AlarmBoxTimer += TimerAdd;
		if (AlarmBoxTimer > 300) { AlarmBoxTimer = -300; }

		if (BK.BrightManualTimer > 0) {
			if (BK.BrightManualTimer > TimerAdd) BK.BrightManualTimer -= TimerAdd;
			else BK.BrightManualTimer = 0;
		}

		// Сторожевой таймер данных (защита от переполнения)
		if (DataLossTimer < 60000) {
			DataLossTimer += TimerAdd;
		}
	}

	// Топливо и проверка зажигания — раз в 100 мс
	if (FuelTimer >= 100) {
		build_fuel(FuelTimer);
		FuelTimer = 0;
		power_n_light_status();              // проверка ЗЗ + день/ночь
	}

		// === КРИТИЧЕСКАЯ ОШИБКА: ДДМ (потеря давления масла) ===
	#if defined(INT_OIL_PIN) || defined(INT_HAND_BRAKE)
		if (CRITICAL_ALARM_ACTIVE()) {
			OCR2B = 155; // Врубаем подсветку (у нас же TOP=155)
			BK.BrightManualTimer = 1000; 
			alarm_beep(1, TimerAdd);     // прерывистый сигнал аварии
		} else {
			alarm_beep(0, 0);            // снимаем звук, если авария закончилась
		}
	#endif

	// === Колокольчик скорости / ручника (работает независимо от аварии) ===
	// speed_chime() рассчитан на вызов раз в 10 мс — вызываем его по таймеру.
	// Во время аварии бузером владеет alarm_beep(), поэтому молчим.
	#ifdef INT_HAND_BRAKE
		if (!CRITICAL_ALARM_ACTIVE()) {
			if (ChimeTimer >= 10) {
				ChimeTimer = 0;
				speed_chime();
			}
		} else {
			ChimeTimer = 0;
		}
	#endif

	#ifdef DEBUG_MODE
		// === ТЕСТ: ШИМ подсветки приборки (PD5 / OC1A) ===
		// Ведём OCR1A вручную (автояркость глушится внутри функции).
		debug_pwm_panel_test(TimerAdd);
	#endif

	// Автояркость — раз в 150 мс
	if (BrightTimer >= 150) {
		BrightTimer = 0;
		lcd_auto_bright();
	}

	// DS18B20 опрос — раз в 500 мс
	if (TempTimer >= 100) {
		TempTimer = 0;
		ds18b20_poll();
	}
}

#ifdef DEBUG_MODE
	static void debug_mode() {
		//SET_PIN_HIGH(INT_IGN_PIN);

		DataSize = 100;   // ← ФИКС: между 74 и 105 → нет сдвига индексов
		DataStatus = 2;

		//BK.ScreenMode = 3;

		BK.CountCE[0] = 1;	// Ошибки CE.
		BK.CountCE[2] = 2;
		BK.CountCE[5] = 3;
		BK.CountCE[9] = 4;
		BK.CountCE[11] = 5;
		BK.CountCE[12] = 6;
		BK.CountCE[16] = 7;
		BK.CountCE[20] = 8;

		//return;
		//EcuData[1] = 0x09;		// RPM x1.
		//EcuData[2] = 0x80;

		EcuData[3] = 0x07;		// ДАД x64.
		EcuData[4] = 0x80;

		EcuData[5] = 0x13;		// Напряжение сети x400.
		EcuData[6] = 0x10;

		EcuData[7] = 0x01;		// Температура ОЖ x4.
		EcuData[8] = 0x70;

		EcuData[9] = 0x02;		// УОЗ x32.
		EcuData[10] = 0xcc;

		EcuData[13] = 0x00;		// УОЗ ДД x32.
		EcuData[14] = 0x00;

		EcuData[18] = 0xac;		// TPS x2.

		EcuData[19] = 0x01;		// Напряжение x400.
		EcuData[20] = 0x5c;

		EcuData[23] = 0x00;		// Ошибки CE.
		EcuData[24] = 0x00;
		EcuData[25] = 0x00;
		EcuData[26] = 0x00;

		EcuData[27] = 0xc7;		// IAC x2.

		//EcuData[29] = 0x0B;		// Скорость x32.
		//EcuData[30] = 0xE0;

		EcuData[34] = 0x3e;		// Расход топлива гц x256.
		EcuData[35] = 0xe6;

		EcuData[36] = 0x00;		// Температура воздуха x4.
		EcuData[37] = 0x85; //^ 0xff;

		EcuData[52] = 0xff;		// Лямбда коррекция x512.
		EcuData[53] = 0x0b; // ^ 0xff;

		EcuData[62] = 0x17;		// AFR x128.
		EcuData[63] = 0x5a;

		EcuData[81] = 0x5e;		// Inj Duty x2.

		EcuData[84] = 0xb6;		// Fan PWM x2.

		//BK.DistDay = 151000;
		//BK.DistAll = 23800000;

		//BK.FuelDay = 14400;
		//BK.FuelAll = 2104000;
	}

	// Тест ШИМ подсветки приборной панели (PD5 / OC1A).
	// Ведём OCR1A вручную и блокируем автояркость (BrightManualTimer),
	// иначе lcd_auto_bright() → apply_brightness() перезапишет OCR1A.
	// Побочный эффект: пока идёт тест, автояркость заморожена (и TFT тоже).
	static void debug_pwm_panel_test(uint16_t dt) {
		static uint16_t pwm_timer  = 0;
		static uint8_t  pwm_inited = 0;
		static uint8_t  pwm_high   = 0;

		// Блокируем автояркость (каждый вызов продлевает «ручной» режим)
		BK.BrightManualTimer = 5000;

		if (!pwm_inited) {
			pwm_inited = 1;
			pwm_high   = 0;
			pwm_timer  = 0;
			OCR1A = PWM_TEST_LEVEL_A;
			return;
		}
		if (dt == 0) { return; }

		pwm_timer += dt;
		if (pwm_timer >= PWM_TEST_PERIOD_MS) {
			pwm_timer -= PWM_TEST_PERIOD_MS;
			pwm_high ^= 1;
			OCR1A = pwm_high ? PWM_TEST_LEVEL_B : PWM_TEST_LEVEL_A;
		}
	}

#endif

// Прерывание при совпадении регистра сравнения OCR0A на таймере 0 каждую 1мс. 
ISR (TIMER0_COMPA_vect) {
    TCNT0 = 0;
    MainTimer++;

    // Опрос кнопок каждые 25 мс НЕЗАВИСИМО от loop() и SPI
    static uint8_t btn_div = 0;
    if (++btn_div >= 25) {
        btn_div = 0;
        buttons_update();
    }
}



