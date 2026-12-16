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
// adc.c
#include <stdint.h>
#include <avr/io.h>

#include "adc.h"

// Сколько «холостых» преобразований выполнять после смены канала MUX.
// Перекрёстные наводки между соседними каналами (напр. PA6 фоторезистор →
// PA7 давление масла) возникают из-за ёмкости выборки-хранения (S/H ~14 пФ),
// которая после переключения мультиплексора ещё «помнит» напряжение
// предыдущего канала. Одного замера хватает для низкоомных источников;
// для высокоомных (фоторезистор) лучше выбросить два.
#define ADC_FLUSH_SAMPLES   2

// Ожидание окончания преобразования ADC с таймаутом.
// Без таймаута while (ADCSRA & (1<<ADSC)) висит вечно, если ADC-клок
// не идёт (неверные фьюзы / нет AVCC / REFS) — теперь возвращаем управление.
// 1 — ок, 0 — таймаут.
static uint8_t adc_wait_done(void) {
	uint16_t timeout = 20000U;
	while (ADCSRA & (1 << ADSC)) {
		if (--timeout == 0) { return 0; }
	}
	return 1;
}

void adc_init(void) {
	// REFS1:REFS0 = 01 → AVCC с внешним конденсатором на AREF
	ADMUX  = (1 << REFS0);
	// ADEN = 1, делитель /128 → 20 МГц / 128 = 156 кГц (в пределах 200 кГц)
	ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

	// Один «холостой» замер, чтобы ADC стабилизировался
	ADCSRA |= (1 << ADSC);
	(void)adc_wait_done();
}

uint16_t read_ADC(uint8_t channel) {
	// Смена канала (5-битный MUX, single-ended каналы 0..7)
	ADMUX  = (1 << REFS0) | (channel & 0x07);

	// Холостые преобразования после смены канала — выбрасываем мусор
	// от ёмкости S/H предыдущего канала (см. ADC_FLUSH_SAMPLES).
	for (uint8_t i = 0; i < ADC_FLUSH_SAMPLES; i++) {
		ADCSRA |= (1 << ADSC);
		(void)adc_wait_done();
	}

	ADCSRA |= (1 << ADSC);
	(void)adc_wait_done();
	return ADC;
}

/*
val / 2 (2¹) == val >> 1

val / 4 (2²) == val >> 2

val / 8 (2³) == val >> 3

val / 16 (2⁴) == val >> 4

val / 32 (2⁵) == val >> 5

val / 64 (2⁶) == val >> 6

val / 128 (2⁷) == val >> 7

val / 256 (2⁸) == val >> 8*/ 

#define ADC_SAMPLES 64
#define ADC_SHIFT   6  

uint16_t read_ADC_avg(uint8_t channel) {
    uint32_t sum = 0;
    
    // Настраиваем канал
    ADMUX = (1 << REFS0) | (channel & 0x07);

    // Холостые преобразования: первые замеры после смены канала MUX —
    // мусор от ёмкости S/H предыдущего канала (перекрёстные наводки).
    for (uint8_t i = 0; i < ADC_FLUSH_SAMPLES; i++) {
        ADCSRA |= (1 << ADSC);
        (void)adc_wait_done();
    }

    for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
        ADCSRA |= (1 << ADSC);
        if (!adc_wait_done()) break;   // таймаут — не висим
        sum += ADC;
    }
    
    // Супербыстрое деление через сдвиг
    return (uint16_t)(sum >> ADC_SHIFT);
}

// Скользящее среднее (окно 8 значений)
// Берет 8 последних усредненных значений и выдает их среднее.
uint16_t read_ADC_smoothed(uint8_t channel) {
    #define WINDOW_SIZE 8
    static uint16_t buffer[WINDOW_SIZE] = {0};
    static uint8_t index = 0;
    static uint32_t sum = 0;
    static uint8_t is_ready = 0;

    // Сначала берем 64 замера (убираем ВЧ-помехи)
    uint16_t raw = read_ADC_avg(channel);

    if (!is_ready) {
        // При старте заполняем весь буфер первым значением
        for (uint8_t i = 0; i < WINDOW_SIZE; i++) {
            buffer[i] = raw;
        }
        sum = (uint32_t)raw * WINDOW_SIZE;
        is_ready = 1;
    } else {
        // Вычитаем самое старое значение из суммы, добавляем новое
        sum -= buffer[index];
        sum += raw;
        buffer[index] = raw;
        
        // Двигаем индекс по кругу (кольцевой буфер)
        index++;
        if (index >= WINDOW_SIZE) index = 0;
    }

    // Делим на 8 (быстрый сдвиг)
    return (uint16_t)(sum >> 3); 
}