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
#ifndef _UART_H_
	#define _UART_H_

	#include "configuration.h" // <--- Подключаем конфиг для MAX_DATA_SIZE

	#define UART_BAUD_RATE 115200UL

	extern uint8_t EcuData[MAX_DATA_SIZE + 2]; // <--- +2 для CRC
	extern volatile uint8_t DataSize;
	extern volatile uint8_t DataStatus;
	extern volatile uint8_t NoSignalScreenShown;
	extern int8_t DataShift;
	extern volatile uint16_t DataLossTimer;

	void uart_init();

	// Спецсимволы в пакете данных
	#define FOBEGIN  0x40       // '@'  Начало исходящего пакета
	#define FIOEND   0x0D       // '\r' Конец пакета
	#define FESC     0x0A       // '\n' Символ подмены байта (FESC)
	#define TFOBEGIN 0x82       // Измененный FOBEGIN
	#define TFIOEND  0x83       // Измененный FIOEND
	#define TFESC    0x84       // Измененный FESC
	
#endif