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

//🛠 Исправленный код для 20 МГц
#include <avr/io.h>      // Номера бит в регистрах
#include <avr/interrupt.h> // Для макросов прерываний
#include "macros.h"
#include "pinout.h"

//#include "timers.h"      // Свой заголовок

// Прототипы функций
static void timer_0_init(void);
static void timer_1_init(void);
static void timer_2_init(void);

void timers_init(void) {
	timer_0_init(); // Счётчик времени (~1 мс)
	timer_1_init(); // ШИМ
	timer_2_init(); // ШИМ
}

// Настройка таймера 0: канал A для счёта времени, канал B для ШИМ
// Timer 0: 1 мс тик (без изменений в логике, только проверка)
static void timer_0_init(void) {
	TCCR0A = (1 << WGM01);        // CTC
	TCCR0B = (1 << CS02);         // prescaler 256
	TCNT0  = 0;
	OCR0A  = 77;                  // 78 * 256 / 20e6 = 0.9984 мс
	TIMSK0 = (1 << OCIE0A);
	OCR0B  = 0;
	// PWM на OC0B (PD6) НЕ включаем — Timer0 занят тиком.
}

// Timer 1: Fast PWM 8-bit на OC1A (PD5) и OC1B (PD4)
static void timer_1_init(void) {
    // OC1A (PD5) — ШИМ для панели. OC1B (PD4) — НЕ используем (там цифровой выход).
    TCCR1A = (1 << WGM10) | (1 << COM1A1);   // Fast PWM 8-bit, неинвертированный на OC1A
    TCCR1B = (1 << WGM12) | (1 << CS11);     // prescaler 8 (как в старом коде)
    TCNT1  = 0;
    OCR1A  = 255;
    OCR1B  = 0;   // Не используется, но пусть будет 0
}

static void timer_2_init(void) {
    // Phase Correct PWM (WGM20 = 1, WGM21 = 0)
    // Частота: 20 МГц / (8 * 510) ≈ 4.9 кГц — для подсветки отлично.
    // Главное — нет errata Fast PWM при OCR = 0.
    //TCCR2A = (1 << WGM20) | (1 << COM2A1);
    //TCCR2B = (1 << CS21);
    //TCNT2  = 0;
    //OCR2A  = 255;
    //OCR2B  = 0;
   /* пример
    OCR2A = 0;    // Минимум
    OCR2A = 64;   // ~25%
    OCR2A = 128;  // ~50%
    OCR2A = 192;  // ~75%
    OCR2A = 255;  // Максимум*/ 

    // Новая настройка OCR2B и OCR2A
    // Сначала устанавливаем высокий уровень

    SET_PIN_LOW(TFT_LED_PIN);
    SET_PIN_LOW(BUZZER_PIN);

    // Останавливаем Timer2
    TCCR2A = 0;
    TCCR2B = 0;

    TCNT2 = 0;

    OCR2A = 155;
    OCR2B = 0;

    // Fast PWM, TOP = OCR2A
    // OC2B пока НЕ подключаем к таймеру
    // OC2A пока тоже отключён
    TCCR2A = (1 << WGM21) | (1 << WGM20);
    //TCCR2A |= (1 << COM2B1);// Включить ШИМ на PD6 = OC2B  TFT_LED_PIN
    //TCCR2A &= ~(1 << COM2B1);// Выключить  ШИМ на OC2B  включим позже.

    // Режим 7, предделитель 32
    TCCR2B = (1 << WGM22) | (1 << CS21) | (1 << CS20);
    //TCCR2A |= (1 << COM2A0);   // Включить вывод OC2A PD7 BUZZER_PIN
    //TCCR2A &= ~(1 << COM2A0); // Отключить вывод OC2A
    // Обрати внимание: OCR2A здесь вообще не трогаем!
    /*Важный момент
    У тебя сейчас OCR2A = 155 одновременно задаёт верхнюю границу счётчика
    и звуковую частоту.
    Поэтому:
    - Не изменяй OCR2A при включении бузера.
    - Для подсветки изменяй только OCR2B.
    - Для включения и выключения бузера используй только COM2A0.*/
}

/*
Ключевая команда:
TCCR2A &= ~(1 << COM2B1);
Она отключает аппаратное управление выводом OC2B. 
После этого PD6 снова управляется обычным регистром PORTD.
Обрати внимание: в этой реализации Timer2 продолжает работать для бузера, 
а PD6 остаётся в HIGH до подключения канала OC2B.*/


// Бузер: 0 = выключить, любое другое значение = включить
// Частота фиксированная: около 2003 Гц
/*
    Применение:
    buzzer_set_freq(2000);  // Включить бузер
    buzzer_set_freq(0);     // Выключить бузер*/
void buzzer_set_freq(uint16_t freq)
{
    if (freq == 0)
    {
        // Отключить аппаратный выход OC2A
        TCCR2A &= ~((1 << COM2A1) | (1 << COM2A0));

        // Принудительно LOW
        PORTD &= ~(1 << PD7);

        // buzzer_active = 0;
    }
    else
    {
        // Включить переключение OC2A при совпадении
        TCCR2A &= ~(1 << COM2A1);
        TCCR2A |= (1 << COM2A0);

        // buzzer_active = 1;
    }
}

/*static void backlight_set(uint8_t percent)
{
    if (percent > 100)
        percent = 100;

    if (percent == 0)
    {
        TCCR2A &= ~(1 << COM2B1);
        PORTD &= ~(1 << PD6);
    }
    else if (percent == 100)
    {
        TCCR2A &= ~(1 << COM2B1);
        PORTD |= (1 << PD6);
    }
    else
    {
        OCR2B = (uint8_t)(((uint16_t)(BUZZER_TOP + 1) *
                            percent) / 100);

        TCCR2A |= (1 << COM2B1);
    }
    
}*/

/*Примеры:
    backlight_set(0);    // Подсветка выключена
    backlight_set(25);   // 25%
    backlight_set(50);   // 50%
    backlight_set(75);   // 75%
    backlight_set(100);  // Максимальная яркость*/


//DDRD для PD6 выставим в spi_init() внутри oled.c (см. ниже) — так изменения локализованы.
/*Что изменилось и почему:
Таймер 0: Делитель изменён с 64 на 256 (CS02), а OCR0A установлен в 77. 
Это математически максимально близкое значение к 1 мс, 
которое может выдать 8-битный таймер на 20 МГц.
Таймеры 1 и 2: Конфигурация ШИМ осталась прежней, но я обновил комментарии. 
Из-за роста частоты с 16 до 20 МГц частота ШИМ выросла с ~980 Гц до ~1220 Гц. 
Это абсолютно нормально и даже лучше (меньше мерцания, если это светодиоды, 
или меньше шума, если это моторы).*/