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
// I2C (TWI).

#ifndef _I2C_H_
	#define _I2C_H_

	

	void i2c_init();
	uint8_t i2c_write_array(uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len);
	uint8_t i2c_read_array (uint8_t addr, uint8_t reg, uint8_t* buf, uint8_t len);

	// Результат I²C-сканирования.
	typedef struct {
		uint8_t found[16];   // бит addr установлен = устройство ответило ACK
		uint8_t idle;        // бит0: SCL в покое = 1, бит1: SDA в покое = 1
		uint8_t start_ok;    // 1 = шина сгенерировала START (есть активность)
	} I2C_ScanResult;

	// I²C-сканер: заполняет res (адреса 1..127) и уровни в покое.
	void i2c_scan(I2C_ScanResult* res);

	// ---- Диагностический зонд (НЕЗАВИСИМО от основного драйвера) ----
	// Проверяет:
	//   1) способность пинов PC0/PC1 тянуть линию в 0 и отпускать её;
	//   2) наличие ВНЕШНИХ подтяжек (резисторов модуля);
	//   3) сырые коды TWSR при обращении к DS3231 (0x68).
	typedef struct {
		uint8_t scl_drive_ok;   // 1 = PC0 реально прижимает SCL к 0
		uint8_t sda_drive_ok;   // 1 = PC1 реально прижимает SDA к 0
		uint8_t scl_idle;       // уровень SCL после отпускания (ждём 1)
		uint8_t sda_idle;       // уровень SDA после отпускания (ждём 1)
		uint8_t scl_ext;        // 1 = SCL подтягивается ВНЕШНЕ (без внутр. подтяжки)
		uint8_t sda_ext;        // 1 = SDA подтягивается ВНЕШНЕ (без внутр. подтяжки)
		uint8_t start_status;   // TWSR&0xF8 после START          (ждём 0x08)
		uint8_t addr_status;    // TWSR&0xF8 после SLA+W 0x68      (0x18=ACK / 0x20=NACK)
		uint8_t reg0;           // регистр 0x00 DS3231, если прочитан
		uint8_t read_ok;        // 1 = полное чтение регистра 0x00 удалось
	} I2C_ProbeReport;

	void i2c_probe(I2C_ProbeReport* r);
	


	/*** Статусные коды TWI модуля. ***/
	
	// (TWSR_MASK удалён — использовался только в удалённом ISR.)

	// Общие статусные коды.
	#define TWI_START			0x08	// Передан сигнал START.
	#define TWI_REP_START		0x10	// Передан сигнал REPEATED START.
	#define TWI_ARB_LOST		0x38	// был потерян приоритет.

	// Статусные коды ведущего передатчика.
	#define TWI_MT_ADR_ACK		0x18	// Передан SLA+W, принят ACK.
	#define TWI_MT_ADR_NACK		0x20	// Передан SLA+W, принят NACK.
	#define TWI_MT_DATA_ACK		0x28	// Передан байт данных, принят ACK.
	#define TWI_MT_DATA_NACK	0x30	// Передан байт данных, принят NACK.

	// Статусные коды ведущего приемника.
	#define TWI_MR_ADR_ACK		0x40	// Передан SLA+R, принят ACK.
	#define TWI_MR_ADR_NACK		0x48	// Передан SLA+R, принят NACK.
	#define TWI_MR_DATA_ACK		0x50	// Принят байт данных, возвращен ACK.
	#define TWI_MR_DATA_NACK	0x58	// Принят байт данных, возвращен NACK.

	// Другие статусные коды.
	#define TWI_LOH_STATE		0x38	// Проигран арбитраж на передаче SLA+W или байт данных.
	#define TWI_NO_STATE		0xF8	// Нет доступной информации о состоянии, TWINT=0.
	#define TWI_BUS_ERROR		0x00	// Ошибка шины из-за недопустимого появления сигналов START или STOP.

	// Пользовательские коды.
	#define TWI_SUCCESS			0xFF

#endif