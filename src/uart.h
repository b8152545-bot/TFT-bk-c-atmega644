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