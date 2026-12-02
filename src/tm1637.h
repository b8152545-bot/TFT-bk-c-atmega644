#ifndef _TM1637_H_
	#define _TM1637_H_
	#include <stdint.h>

	void tm1637_init(void);
	void tm1637_set_brightness(uint8_t level);   // 0..7
	void tm1637_clear(void);
	void tm1637_set_segments(uint8_t* seg4);
	void tm1637_show_number(int32_t num, uint8_t dots);
	void tm1637_show_time(uint8_t h, uint8_t m, uint8_t dots);
	uint8_t tm1637_encode_digit(uint8_t digit, uint8_t dot);

#endif