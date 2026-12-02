#ifndef _DS18B20_H_
	#define _DS18B20_H_

	#include <stdint.h>

	void    ds18b20_init(void);
	void    ds18b20_poll(void);              // вызывать каждые ~100 мс
	int16_t ds18b20_get_temp_x16(void);      // температура × 16 (для точности)
	uint8_t ds18b20_is_valid(void);          // 1 = хотя бы раз успешно прочитали

#endif