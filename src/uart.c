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
#include <stdint.h>			// Коротние название int.
#include <avr/interrupt.h>	// Прерывания.

#include "uart.h"			// Свой заголовок.

// Было (округление вниз — на 20 МГц даёт 119047 бод, +3.34%, недопустимо):
//   #define SET_UBRR ((F_CPU / (8UL * UART_BAUD_RATE)) - 1UL)

// Стало (округление к ближайшему → UBRR=21 → 113636 бод, −1.36%, ОК):
#define SET_UBRR ((((F_CPU) + (4UL * UART_BAUD_RATE)) / (8UL * UART_BAUD_RATE)) - 1UL)

//  Массив байтов от SECU и флаг успешного получения данных
uint8_t DataOk = 0;
uint8_t EcuData[MAX_DATA_SIZE + 2] = {0};
// Размер пакета данных
volatile uint8_t DataSize = MAX_DATA_SIZE;
// Позиция в буфере.
volatile uint16_t RxBuffPos = 0;
// Признак, что был принят символ подмены байта.
volatile uint8_t MarkerByte = 0;
// Смещение данных после расширения блока CE
int8_t DataShift = 0;

// Статусы данных от SECU:
// 0 - готов к приему,
// 1 - идет прием пакета,
// 2 - пакет принят, ожидание обработки,
// 3 - ошибка приема.
volatile uint8_t DataStatus = 0;
volatile uint8_t NoSignalScreenShown = 0;

void uart_init() {
	// Подтяжка на RX-пине (PD0), чтобы при отсутствии SECU не было шума
	DDRD  &= ~(1 << PD0);
	PORTD |=  (1 << PD0);

	#ifdef DEBUG_MODE
		UCSR0B &= ~(1 << RXCIE0);   // запретить прерывание приёма
	#endif
	// Сброс регистров настроек, так как загрузчик Arduino может нагадить.
	UCSR0A = 0;
	UCSR0B = 0;
	UCSR0C = 0;

	UCSR0A |= (1 << U2X0);							// Двойная скорость передачи.
	UCSR0C &= ~((1 << UMSEL01) | (1 << UMSEL00));	// Асинхронный режим.
	UCSR0C |= (1 << UCSZ00) | ( 1 << UCSZ01);		// Размер пакета 8 бит.
	UBRR0H = (uint8_t) (SET_UBRR >> 8);				// Настройка скорости.
	UBRR0L = (uint8_t) SET_UBRR;
			
	UCSR0B |= (1 << RXEN0);			// 1 - Только прием.
	UCSR0B |= (1 << RXCIE0);		// Прерывание по завершеию приёма.
}

// Прерывание по окончании приема.
ISR(USART0_RX_vect) {
#ifdef DEBUG_MODE
    UDR0;         // прочитать, сбросить флаг
    return;       // ничего не делаем
#endif
	// Счетчик для определения длины пакета.
	static volatile uint8_t Count = 0;

	uint8_t OneByte = UDR0;		// Получаем байт.
	
	// Если старый пакет еще не обработан (DataStatus == 2), 
	// мы игнорируем все байты, КРОМЕ начала нового пакета '@'.
	if (DataStatus > 1) {
		if (OneByte == FOBEGIN) {
			DataStatus = 1;
			RxBuffPos = 0;
			MarkerByte = 0;
		}
		return;
	}

	switch (OneByte) {
		case FOBEGIN:	// Принят начальный байт.
			DataStatus = 1;
			RxBuffPos = 0;
			MarkerByte = 0;
			break;
		case FIOEND:	// Принят завершающий байт.
			// Для определения длины пакета необходимо получить 4 пакета одинаковой длины подряд.
			if (Count < 4) {
				if (RxBuffPos == DataSize) {
					Count++;
					#ifdef OLD_PARSER
						if (DataSize < 74) { DataShift = 2; }
					#endif
				}
				else {
					Count = 0;
					DataSize = RxBuffPos;
				}
				DataStatus = 0;		// Сброс состояния приема.
			}
			// Если длина совпала, проверяем контрольную сумму
			else if (RxBuffPos == DataSize) {
				uint8_t crc_ok = 1;
				
				// ЗАЩИТА: Реальный пакет SECU не может быть короче 29 байт
				if (DataSize < 29) { 
					crc_ok = 0; 
				}

				if (DataSize >= 87) {
					uint8_t crc0 = 0, crc1 = 0;
					for (uint8_t i = 1; i <= (DataSize - 3); i++) {
						crc0 += EcuData[i];
						crc1 += crc0;
					}
					#ifdef NEV_PARSER
						if (DataSize > 105) {
							crc0 += DataSize - 3;
							crc1 += crc0;
						}
					#endif
					if (crc0 != EcuData[DataSize - 1] || crc1 != EcuData[DataSize - 2]) {
						crc_ok = 0;
					}
				}
				if (crc_ok) {
					DataStatus = 2;
					DataLossTimer = 0; // <--- СБРАСЫВАЕМ ТАЙМЕР ПРИ УСПЕШНОМ ПАКЕТЕ
					NoSignalScreenShown = 0;  // Связь восстановлена
				} else {
					DataStatus = 0; // Битый пакет, сбрасываем
				}
			}
			break;
		case FESC:		// Принят символ подмены байта.
			MarkerByte = 1;
			break;
		default:

			if (MarkerByte) {
                switch (OneByte) {
                    case TFOBEGIN: OneByte = FOBEGIN; break;
                    case TFIOEND:  OneByte = FIOEND;  break;
                    case TFESC:    OneByte = FESC;    break;
                    default:
                        DataStatus = 0;
                        MarkerByte = 0;
                        return;
                }
                MarkerByte = 0;
            }

			// ЗАЩИТА: пишем, только если есть место в массиве
            if (RxBuffPos < MAX_DATA_SIZE + 2) {
                EcuData[RxBuffPos] = OneByte;
                RxBuffPos++;
            } else {
                DataStatus = 0; // Сброс приема при переполнении
            }
            break;
	}
}