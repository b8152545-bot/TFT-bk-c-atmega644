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
// pinout.h — ATmega644 @ 20 МГц
/*
конфиг дисплея OLED 2.42     конвертор уровней
• VCC ➡️                   | VA --------- VB |   5V
• GND ➡️                   | GND ------- GND |   GND
• CS (Chip Select) ➡️      | A5-----------A5 |   PB4     SS
• DC/RS (Data/Command) ➡️  | A4-----------A4 |   PB0     INJ5_P
• RESET (RES) ➡️           | A3---------- A3 |   PB3     EX_CS
• SDA/MOSI ➡️              | A2-----------A2 |   PB5     MOSI
• SCLK/CLK ➡️              | A1-----------A1 |   PB7     SCK
*/


//=============================================================================
//======================== Назначение выводов =================================
//=============================================================================
/*
1  PB5  (MOSI)                          Выход SDA-----OLED
2  PB6  (MISO)                          |
3  PB7  (SCK)                           Выход SCLK----OLED
4       RESET                          
5       VCC                            
6       GND                            
7       (XTAIL2)                       
8       (XTAIL1)                        
9  PD0  (RxD0)                 RxD      
10 PD1  (TxD0)                 TxD      
11 PD2  (INT0)                 REF      Вход (сигнал ручника)   !
-------------------
12 PD3  (INT1)                 PS       Вход  Датчика аварийного давления масла   !
13 PD4  (OC1B)                 IGN1     Выход...ШИМ упр. подсветка стрелок.
14 PD5  (OC1A)                 IGN2     Выход...ШИМ(силовой)упр.свет.прибор.
15 PD6  (OC2B/ICP)             CKPS     Выход  TFT_LED_PIN  (Timer2 канал B) — ШИМ подсветки
16 PD7  (OC2A)                 ECF      Выход  BUZZER_PIN   buzzer
17      VCC
18      GND
19 PC0  (PCNT16/SCL)                    Модуль DS3231
20 PC1  (PCNT17/SDA)                    Модуль DS3231
21 PC2  (PCNT18/TCK)           IGN3     Выход Колокольчик AE86 (Опционально)
22 PC3  (PCNT19/TMS)           IGN4     Выход (силовой)... 
-------------------
23 PC4  (PCNT20/TDO)           TACH_0   |
24 PC5  (PCNT21/TD)            IGN5     Выход  упр.пит.  POWER_RELAY_PIN 
25 PC6  (PCNT22/TOSC1)         INJ2     Вход зажигания
26 PC7  (PCNT23/TOSC2)         INJ4     Вход Датчик температуры ds18b20 
27      AVCC
28      GND
29      AREF
30 PA7  (PCNT7/ADC7)           TPS      Вход Давление масла   !
31 PA6  (PCNT6/ADC6)           ADD_I1   Вход Фоторезистор регулировки яркости   !
32 PA5  (PCNT5/ADC5)           ADD_I2   Вход Кнопка вверх
33 PA4  (PCNT4/ADC4)           ADD_I3   Вход Кнопка влево
-------------------
34 PA3  (PCNT3/ADC3)           ADD_I4   Вход Кнопка вниз
35 PA2  (PCNT2/ADC2)           MAP_S    Вход Топливный бак  !
36 PA1  (PCNT1/ADC1)           VBAT     (ADC здох)  
37 PA0  (PCNT0/ADC0)           TENP     Вход Кнопка вправо
38      VCC
39      GND
40 PB0  (PCNT8/XCK0/T0)        INJ5_P   Выход CS------OLED
41 PB1  (PCNT9/CLKO/T1)        INJ1     Выход CLK-----TM1637
42 PB2  (PCNT10/AIN0/INT2)     INJ3     Выход DIO-----TM1637 
43 PB3  (PCNT11/AIN1/OC0A)     EX_CS    Выход DC------OLED
44 PB4  (PCNT12/SS/OC0B)       E_RxD    Вход (+5V --- OLED_RESET)
*/

#ifndef _PINOUT_H_
	#define _PINOUT_H_
	// ---- ILI9341 TFT: 4-wire SPI (write-only) ----
	// PB5 = MOSI, PB7 = SCK, PB4 = CS, PB0 = DC, PB3 = RST, PD6 = LED (PWM)
	#define TFT_CS_PIN        B, 4
	#define TFT_DC_PIN        B, 0
	#define TFT_RST_PIN       B, 3
	#define TFT_LED_PIN       D, 6   // OC2B (Timer2 канал B) — ШИМ подсветки

	// ---- Кнопки (PORTA) ----
	#define BUTTON_UP_PIN     A, 5
	#define BUTTON_DOWN_PIN   A, 0
	#define BUTTON_LEFT_PIN   A, 4
	#define BUTTON_RIGHT_PIN  A, 3

	// ---- Входы ----
	#define INT_IGN_PIN       C, 6    // Зажигание ON (LOW = зажигание включено)
	#define INT_OIL_PIN       D, 3    // Датчик аварийного давления масла
	#define INT_HAND_BRAKE    D, 2    // Ручник
	#define PHOTO_SENSOR_PIN  A, 6    // Фоторезистор (ADC6)
	#define FUEL_TANK_PIN     A, 2    // Уровень топлива (ADC2)
	#define OIL_PRESSURE_PIN  A, 7    // Датчик давления масла (ADC7)
	#define DS18B20_PIN       C, 7    // DS18B20 (1-Wire, опционально)

	// ---- Выходы ----
	#define POWER_RELAY_PIN   C, 5    // Удержание питания
	#define BUZZER_PIN        D, 7    // PD7 = OC2A AE86 buzzer
	#define TM1637_CLK_PIN    B, 1
	#define TM1637_DIO_PIN    B, 2

	
	#define PWM_ARROW_PIN     D, 4    // PD4 = Стрелки
	#define PWM_PANEL_PIN     D, 5	  // PD5 = OC1A (приборка)
	#define PWM_LABEL_PIN     C, 4	  // (надпись P.R.M.)

#endif