#ifndef _RTC_H_
	#define _RTC_H_
	#include <stdint.h>

	typedef struct {
		uint8_t hour;
		uint8_t minute;
		uint8_t second;
	} RTC_Time;

	uint8_t rtc_init(void);          // 1 = OK, 0 = нет ответа
	uint8_t rtc_get_time(RTC_Time* t);
	uint8_t rtc_set_time(uint8_t h, uint8_t m, uint8_t s);

#endif