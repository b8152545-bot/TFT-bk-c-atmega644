#ifndef _DADM_H_
	#define _DADM_H_

	void test_oil_pressure(uint8_t Mode);
	void update_oil_alarm(uint16_t dt);
	
	extern uint8_t OilPressureState;   // <--- ВОТ ЭТА СТРОКА (я её пропустил)
	extern uint8_t OilPressureAlarm;

#endif