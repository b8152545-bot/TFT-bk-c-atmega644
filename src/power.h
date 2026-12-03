#ifndef _POWER_H_
	#define _POWER_H_

	void power_n_light_status(void);
	void lcd_auto_bright(void);
	void speed_chime(void);
	void alarm_beep(uint8_t active, uint16_t dt);   // прерывистый сигнал аварии
	void power_off(void);
	void soft_reset(void);
	void apply_brightness(uint8_t lcd_val);
	uint8_t calc_target_bright(void);
	void beep_short(void);

#endif