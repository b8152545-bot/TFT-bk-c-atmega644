#include <avr/io.h>
#include <stdint.h>
#include <avr/interrupt.h>

#include "i2c.h"

volatile uint8_t Status = 0;
volatile uint8_t Ready = 1;
uint8_t *SendBufer;
uint16_t BuferSize;

//---------------------------------------------------------
// Инициализация TWI
//---------------------------------------------------------
void i2c_init(void) {
	TWCR = 0;
	TWBR = 92;            // 100 кГц @ 20 МГц
	TWSR &= ~((1 << TWPS1) | (1 << TWPS0));
}

void i2c_send_array(uint8_t *Array, uint16_t ArrSize) {
	if (!Ready) { return; }
	SendBufer = Array;
	BuferSize = ArrSize;

	TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN) | (1 << TWIE);
	Ready = 0;
}

uint8_t i2c_ready(void) {
	cli();
	uint8_t RD = Ready;
	sei();
	return RD;
}

uint8_t i2c_get_status(void) {
	cli();
	uint8_t CurrentStatus = Status;
	sei();
	return CurrentStatus;
}

//---------------------------------------------------------
// ISR: только асинхронная передача (для OLED)
//---------------------------------------------------------
ISR (TWI_vect) {
	static uint16_t BufferPos;
	Status = TWSR & TWSR_MASK;

	switch (Status) {
		case 0x08:
		case 0x10:
			TWDR = (SendBufer[0] << 1) | 0;
			TWCR = (1 << TWINT) | (1 << TWEN) | (1 << TWIE);
			BufferPos = 1;
			break;

		case 0x18:
			TWDR = SendBufer[BufferPos];
			BufferPos++;
			TWCR = (1 << TWINT) | (1 << TWEN) | (1 << TWIE);
			break;

		case 0x28:
			if (BufferPos < BuferSize) {
				TWDR = SendBufer[BufferPos];
				BufferPos++;
				TWCR |= (1 << TWINT);
			}
			else {
				TWCR = (1 << TWINT) | (1 << TWEN) | (1 << TWSTO);
				Status = TWI_SUCCESS;
				Ready = 1;
			}
			break;

		case 0x20:
		case 0x30:
		default:
			TWCR = (1 << TWINT) | (1 << TWEN) | (1 << TWSTO);
			Ready = 1;
			break;
	}
}
// ← ISR ЗАКРЫТ. Теперь всё, что ниже — на глобальном уровне.

//---------------------------------------------------------
// Синхронный доступ (для RTC, без прерываний)
//---------------------------------------------------------
uint8_t i2c_write_array(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len) {
	while (!Ready) { }
	Ready = 0;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));

	TWDR = (addr << 1) | 0;
	TWCR = (1<<TWINT)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));
	if ((TWSR & 0xF8) != 0x18) goto fail;

	TWDR = reg;
	TWCR = (1<<TWINT)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));
	if ((TWSR & 0xF8) != 0x28) goto fail;

	for (uint8_t i = 0; i < len; i++) {
		TWDR = buf[i];
		TWCR = (1<<TWINT)|(1<<TWEN);
		while (!(TWCR & (1<<TWINT)));
		if ((TWSR & 0xF8) != 0x28) goto fail;
	}

	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 1;

fail:
	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 0;
}

uint8_t i2c_read_array(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len) {
	while (!Ready) { }
	Ready = 0;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));

	TWDR = (addr << 1) | 0;
	TWCR = (1<<TWINT)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));
	if ((TWSR & 0xF8) != 0x18) goto fail;

	TWDR = reg;
	TWCR = (1<<TWINT)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));
	if ((TWSR & 0xF8) != 0x28) goto fail;

	TWCR = (1<<TWINT)|(1<<TWSTA)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));

	TWDR = (addr << 1) | 1;
	TWCR = (1<<TWINT)|(1<<TWEN);
	while (!(TWCR & (1<<TWINT)));
	if ((TWSR & 0xF8) != 0x40) goto fail;

	for (uint8_t i = 0; i < len; i++) {
		if (i < len - 1) {
			TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWEA);
		} else {
			TWCR = (1<<TWINT)|(1<<TWEN);
		}
		while (!(TWCR & (1<<TWINT)));
		buf[i] = TWDR;
	}

	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 1;

fail:
	TWCR = (1<<TWINT)|(1<<TWEN)|(1<<TWSTO);
	Ready = 1;
	return 0;
}