#include <stdint.h>
#include <avr/eeprom.h>
#include <math.h>
#include <avr/pgmspace.h>

#include "sensors.h"
#include "configuration.h"
#include "adc.h"
#include "pinout.h"
#include "functions.h" // для build_speed


// Определения таблиц
float VoltTank[TANK_CAL_POINTS];
float VoltOil[OIL_CAL_POINTS];

//---------------------------------------------------------
// Дефолтные линейные таблицы — на случай чистого EEPROM.
// Записываются один раз, потом пользователь калибрует вручную.
//---------------------------------------------------------
void sensors_init_defaults(void) {
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		VoltTank[i] = 0.1f * (float)i;   // 0.0 ... 4.0 В
	}
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		VoltOil[i] = 0.7f * (float)i;    // 0.0 ... 4.2 В
	}
}

//---------------------------------------------------------
// Интерполяция: по напряжению → литры / давление.
// Защита от немонотонности и от нулевых дельт.
//---------------------------------------------------------
#include <math.h>

#include <math.h>

static float interp(const float* table, uint8_t points, float v, float step) {
	uint8_t is_increasing = (table[points - 1] > table[0]);

	// ЖЕСТКО ограничиваем входное напряжение рамками калибровки!
	// Если скачок до 5В, мы всё равно считаем, что это table[0].
	if (is_increasing) {
		if (v < table[0]) v = table[0];
		if (v > table[points - 1]) v = table[points - 1];
	} else {
		if (v > table[0]) v = table[0];
		if (v < table[points - 1]) v = table[points - 1];
	}

	for (uint8_t i = 1; i < points; i++) {
		float dv = table[i] - table[i - 1];
		if (fabs(dv) < 0.0001f) { continue; } 

		// ИСПОЛЬЗУЕМ >= и <=, чтобы не пропустить точные границы
		if ((v >= table[i - 1] && v <= table[i]) || (v <= table[i - 1] && v >= table[i])) {
			return (float)(i - 1) * step + (v - table[i - 1]) * step / dv;
		}
	}
	return 0.0f;
}

/*float sensors_get_fuel_liters(void) {
    uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);
    float v = (float)adc * REFERENCE_VOLTAGE / 1024.0f;
    float raw_fuel = 0.0f;

    // 1. Получаем "сырое" значение (твоя логика для 41-го литра)
    if (v > 0.1f && v <= VoltTank[TANK_CAL_POINTS - 1]) {
        raw_fuel = 41.0f;
    } else {
        raw_fuel = interp(VoltTank, TANK_CAL_POINTS, v, 1.0f);
    }

	// Как подобрать коэффициенты (если захочешь покрутить)
	// alpha = 0.03f (на ходу) — цифра будет "задумчивой". 
	// Если бензин сильно плещет, можешь уменьшить до 0.01f. 
	// Если наоборот, кажется, что показания вообще замерли намертво — увеличь до 0.05f.
	// alpha = 0.30f (на стоянке) — при заливке бензина цифра будет плавно расти 
	// в течение пары секунд. Вполне комфортно для глаза.
    // 2. УМНЫЙ ФИЛЬТР (Зависит от скорости)
    static float filtered_fuel = 0.0f;
    static uint8_t first_run = 1;

    if (first_run) {
        filtered_fuel = raw_fuel;
        first_run = 0;
    } else {
        // Узнаем скорость (29 - индекс скорости в SECU)
        float speed = build_speed(29);
        float alpha;

        if (speed > 3.0f) {
            // НА ХОДУ: Бензин плещется. Делаем очень плавный фильтр.
            // Цифра будет меняться медленно, сглаживая волны.
            alpha = 0.03f; 
        } else {
            // СТОИМ (например, на заправке): Надо видеть реальный уровень.
            // Быстро догоняем новое значение.
            alpha = 0.30f;
        }

        // Формула сглаживания: (Старое + (Новое - Старое) * Коэффициент)
        filtered_fuel = filtered_fuel + alpha * (raw_fuel - filtered_fuel);
    }

    return filtered_fuel;
}*/

float sensors_get_fuel_liters(void) {
    uint16_t adc = read_ADC_avg(ADC_FUEL_CHANNEL);
    float v = (float)adc * REFERENCE_VOLTAGE / 1024.0f;
    float raw_fuel = 0.0f;

    // 1. Получаем "сырое" значение
    if (v > 0.1f && v <= VoltTank[TANK_CAL_POINTS - 1]) {
        raw_fuel = 41.0f;
    } else {
        raw_fuel = interp(VoltTank, TANK_CAL_POINTS, v, 1.0f);
    }

    // 2. МЕДИАННЫЙ ФИЛЬТР (Массив из 5 значений)
    #define FILTER_SIZE 5
    static float fuel_buffer[FILTER_SIZE] = {0};
    static uint8_t buf_index = 0;
    static uint8_t is_ready = 0;

    // Кладем новое значение в кольцевой буфер
    fuel_buffer[buf_index] = raw_fuel;
    buf_index++;
    if (buf_index >= FILTER_SIZE) {
        buf_index = 0;
        is_ready = 1; // Ждем, пока наберется 5 значений при старте
    }

    // Пока массив не заполнился, выдаем сырое значение
    if (!is_ready) return raw_fuel;

    // Копируем массив для сортировки (чтобы не испортить оригинал)
    float temp[FILTER_SIZE];
    for (uint8_t i = 0; i < FILTER_SIZE; i++) {
        temp[i] = fuel_buffer[i];
    }

    // Сортировка пузырьком (для 5 элементов работает моментально)
    for (uint8_t i = 0; i < FILTER_SIZE - 1; i++) {
        for (uint8_t j = 0; j < FILTER_SIZE - i - 1; j++) {
            if (temp[j] > temp[j + 1]) {
                float swap = temp[j];
                temp[j] = temp[j + 1];
                temp[j + 1] = swap;
            }
        }
    }

    // Возвращаем медиану (серединное значение)
    return temp[FILTER_SIZE / 2]; 
}

float sensors_get_oil_pressure(void) {
	uint16_t adc = read_ADC_avg(ADC_OIL_CHANNEL);
	float v = (float)adc * REFERENCE_VOLTAGE / 1024.0f;
	float current_oil = interp(VoltOil, OIL_CAL_POINTS, v, 1.0f);
    
    static float oil_filtered = 0.0f;
    static uint8_t oil_first = 1;
    
 
    // Плавное сглаживание (чтобы цифры не дёргались)
    // 0.8 — старые данные, 0.2 — новые. Чем больше 0.2, тем быстрее реакция.
    if (oil_first) { oil_filtered = current_oil; oil_first = 0; }
    else { oil_filtered = (oil_filtered * 0.8f) + (current_oil * 0.2f); }

    // Ограничение 0..6 кгс/см2
    if (oil_filtered < 0.0f) oil_filtered = 0.0f;
    if (oil_filtered > 6.0f) oil_filtered = 6.0f;


	return oil_filtered;
}

//---------------------------------------------------------
// Сохранение калибровок в EEPROM (адреса — как в оригинале)
//---------------------------------------------------------
void sensors_save_tank(void) {
	for (uint8_t i = 0; i < TANK_CAL_POINTS; i++) {
		eeprom_update_float((float*)(25 + i * 4), VoltTank[i]);
	}
}

#ifdef SAVE_EEPROM_FUEL

    //=========================================================
	//======== ЗАПИСЬ В EEPROM ================================
	//=========================================================
	#define TANK_CAL_POINTS  41
	#define TANK_EEPROM_ADDR 25

	// Тарировочная таблица датчика топлива (в милливольтах)
	const float TankCalibration[TANK_CAL_POINTS] PROGMEM = {
		3688.0f,  //  0 л
		3644.0f,  //  1 л
		3606.0f,  //  2 л
		3504.0f,  //  3 л
		3446.0f,  //  4 л
		3393.0f,  //  5 л
		3342.0f,  //  6 л
		3324.0f,  //  7 л
		3276.0f,  //  8 л
		3212.0f,  //  9 л
		3138.0f,  // 10 л
		3072.0f,  // 11 л
		3031.0f,  // 12 л
		3020.0f,  // 13 л
		2981.0f,  // 14 л
		2927.0f,  // 15 л
		2862.0f,  // 16 л
		2810.0f,  // 17 л
		2791.0f,  // 18 л
		2735.0f,  // 19 л
		2668.0f,  // 20 л
		2598.0f,  // 21 л
		2519.0f,  // 22 л
		2441.0f,  // 23 л
		2383.0f,  // 24 л
		2320.0f,  // 25 л
		2257.0f,  // 26 л
		2189.0f,  // 27 л
		2117.0f,  // 28 л
		2039.0f,  // 29 л
		1962.0f,  // 30 л
		1880.0f,  // 31 л
		1793.0f,  // 32 л
		1706.0f,  // 33 л
		1604.0f,  // 34 л
		1508.0f,  // 35 л
		1401.0f,  // 36 л
		1300.0f,  // 37 л
		1184.0f,  // 38 л
		1063.0f,  // 39 л
		821.0f    // 40 л
	};

	//---------------------------------------------------------
	// Запись тарировочной таблицы топлива в EEPROM
	//---------------------------------------------------------
	void array_save_tank(void)
	{
		for (uint8_t i = 0; i < TANK_CAL_POINTS; i++)
		{
			float value_mv = pgm_read_float(&TankCalibration[i]);
			
			// ДЕЛИМ НА 1000, чтобы получить Вольты!
			float value_v = value_mv / 1000.0f;

			// Обновляем оперативную копию (чтобы сразу заработало без перезагрузки)
			VoltTank[i] = value_v;

			// Записываем в EEPROM
			eeprom_update_float(
				(float*)(uintptr_t)(TANK_EEPROM_ADDR + i * sizeof(float)),
				value_v
			);
		}
	}

#endif


void sensors_save_oil(void) {
	for (uint8_t i = 0; i < OIL_CAL_POINTS; i++) {
		eeprom_update_float((float*)(189 + i * 4), VoltOil[i]);
	}
}

#ifdef SAVE_EEPROM_OIL

    //=========================================================
	//======== ЗАПИСЬ В EEPROM ================================
	//=========================================================
	#define OIL_CAL_POINTS_LOCAL  7
	#define OIL_EEPROM_ADDR       189

	// Тарировочная таблица датчика масла (в милливольтах)
	const float OilCalibration[OIL_CAL_POINTS_LOCAL] PROGMEM = {
		4012.0f,  //  0 кгс/см²
		3949.0f,  //  1 кгс/см²
		3833.0f,  //  2 кгс/см²
		3688.0f,  //  3 кгс/см²
		3407.0f,  //  4 кгс/см²
		3248.0f,  //  5 кгс/см²
		3064.0f   //  6 кгс/см²
	};

	//---------------------------------------------------------
	// Запись тарировочной таблицы масла в EEPROM
	//---------------------------------------------------------
	void array_save_oil(void)
	{
		for (uint8_t i = 0; i < OIL_CAL_POINTS_LOCAL; i++)
		{
			float value_mv = pgm_read_float(&OilCalibration[i]);
			
			// ДЕЛИМ НА 1000, чтобы получить Вольты!
			float value_v = value_mv / 1000.0f;

			// Обновляем оперативную копию
			VoltOil[i] = value_v;

			// Записываем в EEPROM
			eeprom_update_float(
				(float*)(uintptr_t)(OIL_EEPROM_ADDR + i * sizeof(float)),
				value_v
			);
		}
	}

#endif