#ifndef _SENSORS_H_
	#define _SENSORS_H_

	// Калибровочные таблицы датчиков хранятся как «сырые» отсчёты АЦП (0..1023).
	#include <stdint.h>
	#include "configuration.h"     // ← ДОБАВИТЬ: TANK_CAL_POINTS, OIL_CAL_POINTS

	extern uint16_t ADC_Tank[TANK_CAL_POINTS];   // сырые значения АЦП (0..1023)
	extern uint16_t ADC_Oil[OIL_CAL_POINTS];     // сырые значения АЦП (0..1023)

	void  sensors_init_defaults(void);
	void  sensors_save_tank(void);
	void  sensors_load_tank(void);   // перечитать тарировку бака из EEPROM (отмена калибровки)
	void  array_save_tank(void);
	void  sensors_save_oil(void);
	void  sensors_load_oil(void);    // перечитать тарировку масла из EEPROM (отмена калибровки)
	void array_save_oil(void);

	uint16_t sensors_get_fuel_liters(void);    // десятые доли литра (415 = 41.5 л)
	uint16_t sensors_get_oil_pressure(void);   // десятые доли кгс/см²

#endif