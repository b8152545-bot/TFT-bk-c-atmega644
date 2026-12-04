// adc.h
#ifndef _ADC_H_
	#define _ADC_H_

	#include <stdint.h>

	void     adc_init(void);
	uint16_t read_ADC(uint8_t channel);
	uint16_t read_ADC_avg(uint8_t channel);
	uint16_t read_ADC_smoothed(uint8_t channel);

#endif