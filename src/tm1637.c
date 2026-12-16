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
#include <avr/pgmspace.h>
#include <util/delay.h>

#include "tm1637.h"

#define DIO_PIN          1               
#define CLK_PIN          2
// Пины (совпадают с pinout.h)
#define TM_CLK_HIGH()   (PORTB |=  (1 << CLK_PIN))
#define TM_CLK_LOW()    (PORTB &= ~(1 << CLK_PIN))
#define TM_DIO_HIGH()   (PORTB |=  (1 << DIO_PIN))
#define TM_DIO_LOW()    (PORTB &= ~(1 << DIO_PIN))
#define TM_DIO_READ()   (PINB  &  (1 << DIO_PIN))
#define TM_DIO_OUT()    (DDRB  |=  (1 << DIO_PIN))
#define TM_DIO_IN()     (DDRB  &= ~(1 << DIO_PIN))

static uint8_t Brightness = 7;

static void tm_start(void) {
	TM_CLK_HIGH(); TM_DIO_HIGH(); _delay_us(5);
	TM_DIO_LOW();  _delay_us(2);
	TM_CLK_LOW();  _delay_us(2);
}

static void tm_stop(void) {
	TM_CLK_LOW();  _delay_us(5);
	TM_DIO_LOW();  _delay_us(5);
	TM_CLK_HIGH(); _delay_us(5);
	TM_DIO_HIGH(); _delay_us(5);
}

static void tm_send_byte(uint8_t b) {
	for (uint8_t i = 0; i < 8; i++) {
		TM_CLK_LOW();
		if (b & 0x01) TM_DIO_HIGH(); else TM_DIO_LOW();
		_delay_us(5);
		TM_CLK_HIGH();
		_delay_us(5);
		b >>= 1;
	}
	// ACK от TM1637
	TM_CLK_LOW();
	TM_DIO_IN();  TM_DIO_HIGH();   // отпустили + pull-up
	_delay_us(5);
	TM_CLK_HIGH();
	_delay_us(5);
	TM_CLK_LOW();
	TM_DIO_OUT();
}

void tm1637_init(void) {
	DDRB |= (1 << 1) | (1 << 2);
	TM_CLK_HIGH();
	TM_DIO_HIGH();
	//tm1637_clear();
	tm1637_set_brightness(0);
}

void tm1637_set_brightness(uint8_t level) {
	if (level > 7) level = 7;
	Brightness = level;
	tm_start();
	tm_send_byte(0x88 | level);   // display ON, brightness 0..7
	tm_stop();
}

void tm1637_clear(void) {
	uint8_t zeros[4] = {0, 0, 0, 0};
	tm1637_set_segments(zeros);
}

void tm1637_set_segments(uint8_t* seg4) {
	// Data command: auto-increment
	tm_start();
	tm_send_byte(0x40);
	tm_stop();

	// Address 0 + 4 data bytes
	tm_start();
	tm_send_byte(0xC0);
	for (uint8_t i = 0; i < 4; i++) { tm_send_byte(seg4[i]); }
	tm_stop();

	// Apply brightness (also display ON)
	tm1637_set_brightness(Brightness);
}

uint8_t tm1637_encode_digit(uint8_t digit, uint8_t dot) {
	static const uint8_t seg[] PROGMEM = {
		0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
	};
	if (digit > 9) return 0;
	uint8_t s = pgm_read_byte(&seg[digit]);
	if (dot) s |= 0x80;
	return s;
}

void tm1637_show_number(int32_t num, uint8_t dots) {
	uint8_t seg[4] = {0, 0, 0, 0};
	if (num < 0) num = -num;
	for (int8_t i = 3; i >= 0; i--) {
		seg[i] = tm1637_encode_digit(num % 10, (dots >> i) & 1);
		num /= 10;
		if (num == 0) break;
	}
	tm1637_set_segments(seg);
}

void tm1637_show_time(uint8_t h, uint8_t m, uint8_t dots) {
	uint8_t seg[4];
	
	// Если час меньше 10, гасим первый разряд, чтобы не было "07:35"
	if (h >= 10) {
		seg[0] = tm1637_encode_digit(h / 10, 0);
	} else {
		seg[0] = 0; // Пустой разряд
	}
	
	seg[1] = tm1637_encode_digit(h % 10, dots);
	seg[2] = tm1637_encode_digit(m / 10, 0);
	seg[3] = tm1637_encode_digit(m % 10, 0);
	tm1637_set_segments(seg);
}