#ifndef _SENSORS_H_
	#define _SENSORS_H_

	/*REFERENCE_VOLTAGE 4.95f   // ← измерь мультиметром на AREF относительно GND*/
	#include <stdint.h>
	#include "configuration.h"     // ← ДОБАВИТЬ: TANK_CAL_POINTS, OIL_CAL_POINTS

	extern float VoltTank[TANK_CAL_POINTS];
	extern float VoltOil[OIL_CAL_POINTS];

	void  sensors_init_defaults(void);
	void  sensors_save_tank(void);
	void  sensors_load_tank(void);   // перечитать тарировку бака из EEPROM (отмена калибровки)
	void  array_save_tank(void);
	void  sensors_save_oil(void);
	void  sensors_load_oil(void);    // перечитать тарировку масла из EEPROM (отмена калибровки)
	void array_save_oil(void);

	float sensors_get_fuel_liters(void);
	float sensors_get_oil_pressure(void);

#endif