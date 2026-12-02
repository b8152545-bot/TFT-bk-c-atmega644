// Экраны БК.

#ifndef _DISPLAY_H_
	#define _DISPLAY_H_

	void draw_init();
	void draw_lcd_main();
	void draw_lcd_second();
	void draw_lcd_acceleration();
	void draw_lcd_ce_errors();
	void draw_lcd_no_signal();
	void draw_screen_change();
	void draw_finish();
	void lcd_acceleration(void);
	void draw_fuel_tank_calibration(void);
	void draw_oil_pressure_calibration(void);
	void draw_time_set(void);
	void draw_tm1637(void);
	void draw_tm1637_settings(void);
	void draw_menu_settings(void);
	void draw_oil_alarm_screen(void);
	void draw_handbrake_alarm_screen(void);
	
#endif