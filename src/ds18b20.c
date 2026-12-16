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
#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#include "ds18b20.h"
#include "pinout.h"

// ---- Макросы для порта PC7 ----
#define OW_DDR   DDRC
#define OW_PORT  PORTC
#define OW_PIN   PINC
#define OW_BIT   7

// ---- Низкоуровневые операции 1-Wire ----
static inline void ow_low(void) {
	OW_DDR  |=  (1 << OW_BIT);     // выход
	OW_PORT &= ~(1 << OW_BIT);     // низкий
}

static inline void ow_release(void) {
	OW_DDR  &= ~(1 << OW_BIT);     // вход (pull-up внешний)
}

static inline uint8_t ow_read(void) {
	return (OW_PIN & (1 << OW_BIT)) ? 1 : 0;
}

// Возвращает 1 если датчик ответил присутствием.
static uint8_t ow_reset(void) {
	ow_low();
	_delay_us(480);
	ow_release();
	_delay_us(70);
	uint8_t presence = !ow_read();   // 0 = присутствует
	_delay_us(410);
	return presence;
}

static void ow_write_bit(uint8_t bit) {
	uint8_t sreg = SREG; cli();      // тайминги критичны
	ow_low();
	if (bit) {
		_delay_us(6);
		ow_release();
		_delay_us(64);
	} else {
		_delay_us(60);
		ow_release();
		_delay_us(10);
	}
	SREG = sreg;
}

static uint8_t ow_read_bit(void) {
	uint8_t sreg = SREG; cli();
	ow_low();
	_delay_us(3);
	ow_release();
	_delay_us(10);
	uint8_t bit = ow_read();
	_delay_us(53);
	SREG = sreg;
	return bit;
}

static void ow_write_byte(uint8_t b) {
	for (uint8_t i = 0; i < 8; i++) {
		ow_write_bit(b & 0x01);
		b >>= 1;
	}
}

static uint8_t ow_read_byte(void) {
	uint8_t b = 0;
	for (uint8_t i = 0; i < 8; i++) {
		b >>= 1;
		if (ow_read_bit()) { b |= 0x80; }
	}
	return b;
}

// ---- Состояние драйвера ----
static int16_t  TempX16   = 0;
static uint8_t  Valid     = 0;
static uint8_t  State     = 0;
static uint8_t  Ticks     = 0;

void ds18b20_init(void) {
	OW_DDR  &= ~(1 << OW_BIT);   // вход
	OW_PORT &= ~(1 << OW_BIT);   // без внутреннего pull-up (он слабый для 1-Wire)
	State = 0;
	Ticks = 0;
	Valid = 0;
}

void ds18b20_poll(void) {
	switch (State) {
		case 0:   // старт конверсии
			if (ow_reset()) {
				ow_write_byte(0xCC);   // SKIP ROM
				ow_write_byte(0x44);   // CONVERT T
				Ticks = 0;
				State = 1;
			}
			break;

		case 1:   // ждём 800 мс (8 тиков × 100 мс)
			Ticks++;
			if (Ticks >= 8) {
				State = 2;
			}
			break;

		case 2:   // читаем scratchpad
			if (ow_reset()) {
				ow_write_byte(0xCC);
				ow_write_byte(0xBE);   // READ SCRATCHPAD
				uint8_t lsb = ow_read_byte();
				uint8_t msb = ow_read_byte();
				// Остальные 7 байт не нужны, но прочитать надо, чтобы датчик освободил шину
				for (uint8_t i = 0; i < 7; i++) { ow_read_byte(); }

				TempX16 = (int16_t)(((uint16_t)msb << 8) | lsb);
				Valid   = 1;
				State   = 0;   // начнём заново
			} else {
				State = 0;     // ошибка — попробуем снова
			}
			break;
	}
}

int16_t ds18b20_get_temp_x16(void) {
	return TempX16;
}

uint8_t ds18b20_is_valid(void) {
	return Valid;
}