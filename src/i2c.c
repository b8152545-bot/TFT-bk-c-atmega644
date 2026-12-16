/*
 * TFT-BK-C (ATmega644P) — бортовой компьютер (БК) для SECU-3.
 *
 * Copyright (C) 2026 borisboris
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Это свободное ПО: его можно распространять и/или изменять на условиях
 * GNU General Public License версии 3 (или более поздней), см. файл LICENSE.
 * Поставляется «КАК ЕСТЬ», без каких-либо гарантий.
 *
 * Проект является доработкой БК Kosh (SECU-3_BK_12864_v2, GPL-3.0).
 * Оригинал: https://secu-3.org/forum/viewtopic.php?t=2332
 *          https://github.com/KoshAlmaron/SECU-3_BK_12864_v2
 */
#include <avr/io.h>
#include <stdint.h>
#include <avr/wdt.h>      // wdt_reset() во время сканирования шины
#include <util/delay.h>   // _delay_us() для замера уровней линий

#include "i2c.h"

//#define SPED_400 // работает,но (сигнал не очень)
//#define SPED_100
#define SPED_50 // (линии без помех)
//#define SPED_10

// Флаг занятости шины. Асинхронного (ISR) доступа больше нет — это
// лишь простая защита от повторного входа в синхронные функции.
volatile uint8_t Ready = 1;

//---------------------------------------------------------
// Инициализация TWI
//---------------------------------------------------------
void i2c_init(void) {
	TWCR = 0;
	#ifdef SPED_400
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0)); // Предделитель = 1
		TWBR = 12;                             // 400 кГц @ 20 МГц
	#endif
	#ifdef SPED_100
		TWBR = 92;            // 100 кГц @ 20 МГц
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
	#endif
	#ifdef SPED_50
		TWBR = 192;			// 50 кГц
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
	#endif	
	#ifdef SPED_10
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
		TWSR |= (1 << TWPS0);  // Предделитель 4
		TWBR = 248;
	#endif	
}

// Асинхронная передача (ISR(TWI_vect), i2c_send_array/i2c_ready/
// i2c_get_status) удалена: дисплей — SPI (ILI9341), ни одна из этих
// функций нигде не вызывалась. Осталась только синхронная часть ниже.

//---------------------------------------------------------
// Синхронный доступ (для RTC, без прерываний)
//
// ВАЖНО: все ожидания здесь — С ТАЙМАУТОМ. Раньше было
//   while (!(TWCR & (1<<TWINT)));
// без ограничения: при «залипшей» шине I2C (нет подтяжек на
// PC0/PC1, КЗ на SDA/SCL, зависший DS3231) программа висела
// навсегда ещё до включения дисплея. Теперь при таймауте
// функции возвращают 0, а шина освобождается (STOP).
//---------------------------------------------------------
#define I2C_WAIT_TIMEOUT  20000U   // ~несколько мс @ 20 МГц

static uint8_t tw_wait_stop(void) {
    uint16_t timeout = I2C_WAIT_TIMEOUT;

    while (TWCR & (1 << TWSTO)) {
        if (timeout == 0) return 0;
        timeout--;
    }

    return 1;
}


// Ждём флаг TWINT. 1 — ок, 0 — таймаут.
static uint8_t tw_wait_twint(void) {
	uint16_t timeout = I2C_WAIT_TIMEOUT;
	while (!(TWCR & (1 << TWINT))) {
		if (--timeout == 0) { return 0; }
	}
	return 1;
}

// Ждём освобождения шины асинхронным ISR. 1 — ок, 0 — таймаут.
static uint8_t tw_wait_ready(void) {
	uint32_t timeout = (uint32_t)I2C_WAIT_TIMEOUT * 20U;
	while (!Ready) {
		if (--timeout == 0) { Ready = 1; return 0; }  // аварийно освобождаем
	}
	return 1;
}

uint8_t i2c_write_array(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len) {
	if (!tw_wait_ready()) return 0;
	Ready = 0;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;

	TWDR = (addr << 1) | 0;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;
	if ((TWSR & 0xF8) != 0x18) goto fail;

	TWDR = reg;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;
	if ((TWSR & 0xF8) != 0x28) goto fail;

	for (uint8_t i = 0; i < len; i++) {
		TWDR = buf[i];
		TWCR = (1<<TWINT)|(1<<TWEN);
		if (!tw_wait_twint()) goto fail;
		if ((TWSR & 0xF8) != 0x28) goto fail;
	}

	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);

	if (!tw_wait_stop()) {
		Ready = 1;
		return 0;
	}

	Ready = 1;
	return 1;

fail:
	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 0;
}

uint8_t i2c_read_array(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len) {
	if (!tw_wait_ready()) return 0;
	Ready = 0;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;

	TWDR = (addr << 1) | 0;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;
	if ((TWSR & 0xF8) != 0x18) goto fail;

	TWDR = reg;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;
	if ((TWSR & 0xF8) != 0x28) goto fail;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;

	TWDR = (addr << 1) | 1;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto fail;
	if ((TWSR & 0xF8) != 0x40) goto fail;

	for (uint8_t i = 0; i < len; i++) {
		if (i < len - 1) {
			TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWEA);
		} else {
			TWCR = (1<<TWINT)|(1<<TWEN);
		}
		if (!tw_wait_twint()) goto fail;
		buf[i] = TWDR;
	}

	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);

	if (!tw_wait_stop()) {
		Ready = 1;
		return 0;
	}

	Ready = 1;
	return 1;

fail:
	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 0;
}

//---------------------------------------------------------
// I²C-сканер (для отладки): пробегает 7-битные адреса 1..127
// и помечает те, что ответили ACK.
// res->found — битовая карта 16 байт (128 бит): установленный бит
// addr = устройство ответило ACK. Также заполняются idle и start_ok.
//
// Безопасен для «залипшей» шины: все ожидания — с таймаутом,
// при первом таймауте сканирование прекращается (не висим).
//---------------------------------------------------------
// Попытка расклинить «залипшую» шину I2C: до 9 тактов SCL, затем STOP.
// Нужна, когда слейв (например, DS3231) удерживает SDA в нуле.
// Возвращает 1, если SDA после процедуры освободилась.
static uint8_t i2c_bus_recover(void) {
	TWCR = 0;                                   // TWI выключен — рулим пинами
	DDRC  &= ~((1 << PC0) | (1 << PC1));        // SCL, SDA — входы
	PORTC &= ~((1 << PC0) | (1 << PC1));        // без внутренних подтяжек
	_delay_us(5);

	// До 9 тактов SCL, пока SDA не поднимется вверх
	for (uint8_t i = 0; i < 9; i++) {
		if (PINC & (1 << PC1)) { break; }       // SDA свободна — хватит
		DDRC |= (1 << PC0);  PORTC &= ~(1 << PC0);  _delay_us(5);  // SCL = 0
		DDRC &= ~(1 << PC0); PORTC &= ~(1 << PC0);  _delay_us(5);  // SCL = 1 (release)
	}

	uint8_t sda_high = (PINC & (1 << PC1)) ? 1 : 0;

	// Формируем STOP: SDA=0 при SCL=1, затем SDA=1
	DDRC |= (1 << PC0);  PORTC &= ~(1 << PC0);  _delay_us(5);      // SCL = 0
	DDRC |= (1 << PC1);  PORTC &= ~(1 << PC1);  _delay_us(5);      // SDA = 0
	DDRC &= ~(1 << PC0); PORTC &= ~(1 << PC0);  _delay_us(5);      // SCL = 1
	DDRC &= ~(1 << PC1); PORTC &= ~(1 << PC1);  _delay_us(5);      // SDA = 1 -> STOP

	return sda_high;
}

void i2c_scan(I2C_ScanResult* res) {
	for (uint8_t i = 0; i < 16; i++) { res->found[i] = 0; }
	res->idle = 0;
	res->start_ok = 0;

	// Сначала попытаться расклинить шину (если слейв держит SDA в нуле)
	i2c_bus_recover();

	/*DDRC  &= ~((1 << PC0) | (1 << PC1));
	PORTC &= ~((1 << PC0) | (1 << PC1));
	TWCR = 0;
	_delay_us(50);*/
	TWCR = 0;

	DDRC &= ~((1 << PC0) | (1 << PC1));

	// Разрешаем внутренние подтяжки
	MCUCR &= ~(1 << PUD);

	PORTC |= (1 << PC0) | (1 << PC1);

	_delay_us(50);

	if (PINC & (1 << PC1)) { res->idle |= 0x02; }
	if (PINC & (1 << PC0)) { res->idle |= 0x01; }

	// На случай незавершённой асинхронной передачи — освобождаем шину
	Ready = 1;

	for (uint8_t addr = 1; addr < 128; addr++) {
		wdt_reset();

		// START
		TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
		if (!tw_wait_twint()) {
			break;
		}

		uint8_t start_status = TWSR & 0xF8;

		if (start_status != 0x08) {
			break;
		}

		res->start_ok = 1;

		// SLA+W
		TWDR = (uint8_t)(addr << 1);
		TWCR = (1<<TWINT)|(1<<TWEN);
		if (!tw_wait_twint()) { break; }

		if ((TWSR & 0xF8) == 0x18) {   // получен ACK — устройство есть
			res->found[addr >> 3] |= (uint8_t)(1 << (addr & 7));
		}

		// STOP
		TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	}

	Ready = 1;
}

//---------------------------------------------------------
// ДИАГНОСТИЧЕСКИЙ ЗОНД (независимо от основного драйвера).
//
// 1) ТЕСТ ПИНОВ PC0/PC1 вручную (TWI выключен, рулим DDR/PORT):
//       прижимаем линию к 0 (DDR=выход, PORT=0) → ждём 0;
//       отпускаем (DDR=вход, внутр. подтяжка)   → ждём 1.
//    • линия не садится в 0  → «мёртвый» выход пина либо КЗ на +5В;
//    • линия не встаёт в 1   → КЗ на GND либо слейв держит шину.
//    Плюс проверяется наличие ВНЕШНИХ подтяжек (резисторы модуля):
//    scl_ext/sda_ext = 1 — подтяжка есть, 0 — линии не тянутся ничем.
//
// 2) СЫРАЯ I²C-ПОСЛЕДОВАТЕЛЬНОСТЬ к DS3231 (0x68) СВОИМИ руками,
//    минуя i2c_read_array/i2c_write_array: снимаем TWSR на каждом шаге.
//       START        → 0x08 (ок) ;
//       SLA+W 0x68   → 0x18 (ACK, устройство есть) / 0x20 (NACK) ;
//    далее чтение регистра 0x00 (секунды).
//
// Нужен, чтобы отличить неисправность ПИНОВ/TWI от неисправности
// модуля или проводки, не доверяя основному драйверу.
//---------------------------------------------------------
void i2c_probe(I2C_ProbeReport* r) {
	// --- обнуляем отчёт ---
	r->scl_drive_ok = 0;  r->sda_drive_ok = 0;
	r->scl_idle = 0;      r->sda_idle = 0;
	r->scl_ext = 0;       r->sda_ext = 0;
	r->start_status = 0xFF; r->addr_status = 0xFF;
	r->reg0 = 0xFF;       r->read_ok = 0;

	// ================= 1. ТЕСТ ПИНОВ =================
	TWCR = 0;                                   // TWI выключен — рулим пинами
	MCUCR &= ~(1 << PUD);                       // разрешить внутренние подтяжки
	DDRC  &= ~((1 << PC0) | (1 << PC1));
	PORTC &= ~((1 << PC0) | (1 << PC1));        // без подтяжек (внешние 4.7к остаются)
	_delay_us(50);

	// --- PC0 = SCL ---
	DDRC |= (1 << PC0);  PORTC &= ~(1 << PC0);  _delay_us(50);   // тянем SCL в 0
	r->scl_drive_ok = (PINC & (1 << PC0)) ? 0 : 1;
	DDRC &= ~(1 << PC0); PORTC |=  (1 << PC0);  _delay_us(50);   // отпускаем + pull-up
	r->scl_idle = (PINC & (1 << PC0)) ? 1 : 0;

	// --- PC1 = SDA (SCL удерживаем в 0, чтобы не было ложного START) ---
	DDRC |= (1 << PC0);  PORTC &= ~(1 << PC0);  _delay_us(10);   // SCL = 0
	DDRC |= (1 << PC1);  PORTC &= ~(1 << PC1);  _delay_us(50);   // тянем SDA в 0
	r->sda_drive_ok = (PINC & (1 << PC1)) ? 0 : 1;
	DDRC &= ~(1 << PC1); PORTC |=  (1 << PC1);  _delay_us(50);   // отпускаем + pull-up
	r->sda_idle = (PINC & (1 << PC1)) ? 1 : 0;
	DDRC &= ~(1 << PC0); PORTC |=  (1 << PC0);  _delay_us(10);   // отпускаем SCL

	// --- Проверка ВНЕШНИХ подтяжек модуля ---
	// Прижимаем линию своим выходом, затем отпускаем БЕЗ внутренней
	// подтяжки. Если линия поднялась в 1 — внешняя подтяжка работает.
	DDRC |= (1 << PC0);  PORTC &= ~(1 << PC0);  _delay_us(20);   // SCL = 0
	DDRC &= ~(1 << PC0); PORTC &= ~(1 << PC0);  _delay_us(200);  // только внешняя!
	r->scl_ext = (PINC & (1 << PC0)) ? 1 : 0;

	DDRC |= (1 << PC1);  PORTC &= ~(1 << PC1);  _delay_us(20);   // SDA = 0
	DDRC &= ~(1 << PC1); PORTC &= ~(1 << PC1);  _delay_us(200);  // только внешняя!
	r->sda_ext = (PINC & (1 << PC1)) ? 1 : 0;

	// Линии — в «третье состояние» (внутренние подтяжки ВЫКЛ)
	PORTC &= ~((1 << PC0) | (1 << PC1));
	DDRC  &= ~((1 << PC0) | (1 << PC1));
	_delay_us(10);

	// ========== 2. СЫРАЯ ПОСЛЕДОВАТЕЛЬНОСТЬ К 0x68 ==========
	TWCR = 0;
	#ifdef SPED_100
		TWBR = 92;            // 100 кГц @ 20 МГц
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
	#endif
	#ifdef SPED_50
		TWBR = 192;			// 50 кГц
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
	#endif
	#ifdef SPED_10
		TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
		TWSR |= (1 << TWPS0);  // Предделитель 4
		TWBR = 248;
	#endif

	// START
	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	if (!tw_wait_twint()) { r->start_status = TWI_NO_STATE; return; }
	r->start_status = TWSR & 0xF8;

	if (r->start_status != 0x08) {              // START не сформирован — шина «больна»
		TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO); tw_wait_stop();
		return;
	}

	// SLA+W (адрес 0x68, запись)
	TWDR = (uint8_t)(0x68 << 1);
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) { r->addr_status = TWI_NO_STATE; goto stop; }
	r->addr_status = TWSR & 0xF8;

	if (r->addr_status != 0x18) {               // нет ACK — дальше нет смысла
		goto stop;
	}

	// Указатель на регистр 0x00
	TWDR = 0x00;
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto stop;
	if ((TWSR & 0xF8) != 0x28) goto stop;

	// REPEATED START + SLA+R
	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	if (!tw_wait_twint()) goto stop;

	TWDR = (uint8_t)((0x68 << 1) | 1);
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto stop;
	if ((TWSR & 0xF8) != 0x40) goto stop;

	// Читаем 1 байт и отвечаем NACK
	TWCR = (1<<TWINT)|(1<<TWEN);
	if (!tw_wait_twint()) goto stop;
	r->reg0 = TWDR;
	r->read_ok = 1;

stop:
	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	tw_wait_stop();

	Ready = 1;   // на случай «зависшей» асинхронной передачи
}

