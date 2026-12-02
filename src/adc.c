// adc.c
#include <stdint.h>
#include <avr/io.h>

#include "adc.h"

void adc_init(void) {
	// REFS1:REFS0 = 01 → AVCC с внешним конденсатором на AREF
	ADMUX  = (1 << REFS0);
	// ADEN = 1, делитель /128 → 20 МГц / 128 = 156 кГц (в пределах 200 кГц)
	ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

	// Один «холостой» замер, чтобы ADC стабилизировался
	ADCSRA |= (1 << ADSC);
	while (ADCSRA & (1 << ADSC)) { }
}

uint16_t read_ADC(uint8_t channel) {
	// Смена канала (5-битный MUX, single-ended каналы 0..7)
	ADMUX  = (1 << REFS0) | (channel & 0x07);
	ADCSRA |= (1 << ADSC);
	while (ADCSRA & (1 << ADSC)) { }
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
    
    for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
        ADCSRA |= (1 << ADSC);
        while (ADCSRA & (1 << ADSC)) { }
        sum += ADC;
    }
    
    // Супербыстрое деление через сдвиг
    return (uint16_t)(sum >> ADC_SHIFT);
}