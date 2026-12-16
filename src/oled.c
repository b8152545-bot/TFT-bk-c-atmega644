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
/*
 * oled.c - SSD1309-compatible drawing API for ILI9341 TFT
 *
 * Target:
 *   MCU:       ATmega644
 *   F_CPU:     20 MHz (define in project/compiler settings)
 *   TFT:       ILI9341, 320x240, SPI
 *   Logical:   128x64 monochrome framebuffer, centered, scale x1
 *
 * Wiring assumed by this driver:
 *   PB7 = SCK
 *   PB5 = MOSI
 *   PB4 = TFT_CS
 *   PB0 = TFT_DC
 *   PB3 = TFT_RST
 *   PD6 = TFT_BL / OC2B (optional PWM backlight)
 *
 * IMPORTANT:
 *   Check these pin assignments against your actual module wiring.
 *   The backlight input must be driven through a suitable transistor/
 *   driver if the module does not provide a logic-level BL input.
 */

#include <stdint.h>

#ifndef F_CPU
# define F_CPU 20000000UL
#endif

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <avr/wdt.h>           // ← ДОБАВИТЬ: wdt_reset()
#include "oled.h"
#include "macros.h"
#include "pinout.h"
#include "blocks.h"
#include "dadm.h"
#include "functions.h"
#include "bkdata.h"


#if F_CPU != 20000000UL
# warning "This driver was configured for a 20 MHz CPU clock"
#endif

#define OLED_WIDTH          128u
#define OLED_HEIGHT         64u
#define DATA_BUFFER_SIZE    ((OLED_WIDTH * OLED_HEIGHT) / 8u)

#define TFT_WIDTH           320u
#define TFT_HEIGHT          240u

// *
// * Logical frame is 128x64, but we ROTATE it 90° CW when sending.
// * After rotation the image on screen is 64x128.
// * Center it on a 320x240 landscape panel:
// *   x: (320 - 64) / 2  = 128
// *   y: (240 - 128) / 2 = 56

#define TFT_ROT_W           64u    // OLED_HEIGHT 
#define TFT_ROT_H           128u   // OLED_WIDTH  
#define TFT_OFF_X           ((TFT_WIDTH  - TFT_ROT_W) / 2u)   // 128 
#define TFT_OFF_Y           ((TFT_HEIGHT - TFT_ROT_H) / 2u)   // 56  

#define COLOR_ON            0xFFFFu
#define COLOR_OFF           0x0000u

// * Set to 1 if the module's backlight input is connected to PD6/OC2B. 
#ifndef TFT_USE_BACKLIGHT_PWM
# define TFT_USE_BACKLIGHT_PWM 1
#endif

uint8_t DataBuffer[DATA_BUFFER_SIZE];

uint8_t DrawMode = 0;
uint8_t Xmin = 0;
uint8_t Ymin = 0;
uint8_t Xmax = OLED_WIDTH - 1;
uint8_t Ymax = OLED_HEIGHT - 1;

const uint8_t *Font = 0;
uint8_t FontFirstSymbol = 0;
uint8_t FontSymbolsCount = 0;
uint8_t FontHeight = 0;
uint8_t FontSpace = 0;

// * --------------------------------------------------------------------------
// * Pin control
// * -------------------------------------------------------------------------- 

#define TFT_CS_LOW()       (PORTB &= (uint8_t)~(1u << PB4))
#define TFT_CS_HIGH()      (PORTB |=  (1u << PB4))
#define TFT_DC_CMD()       (PORTB &= (uint8_t)~(1u << PB0))
#define TFT_DC_DATA()      (PORTB |=  (1u << PB0))
#define TFT_RST_LOW()      (PORTB &= (uint8_t)~(1u << PB3))
#define TFT_RST_HIGH()     (PORTB |=  (1u << PB3))

#if TFT_USE_BACKLIGHT_PWM
// Пересчитываем 0..255 в 0..155, так как TOP таймера теперь 155
# define TFT_BL(value)     (OCR2B = (uint8_t)(((uint16_t)(value) * 155) / 255))
#else
# define TFT_BL(value)     do { (void)(value); } while (0)
#endif

// * --------------------------------------------------------------------------
// * SPI
// * ATmega644 hardware SPI:
// *   PB5 MOSI, PB6 MISO, PB7 SCK, PB4 SS
// * F_CPU / 4 = 5 MHz.
// * -------------------------------------------------------------------------- 

static void spi_init(void) {
    /* Настройка пинов */
    DDRB |= (1u << PB5) | (1u << PB7) | (1u << PB4); // MOSI, SCK, SS(out)
    PORTB |= (1u << PB4);                            // CS inactive
    DDRB |= (1u << PB0) | (1u << PB3);               // DC, RST(out)
    TFT_DC_DATA();
    TFT_RST_HIGH();

    /*
     * Делитель частоты SPI (F_CPU = 20 МГц):
     * 2  = 10.0 МГц (МАКСИМУМ для AVR, может быть нестабильно на длинных проводах)
     * 4  = 5.0 МГц  (текущая рабочая скорость)
     * 8  = 2.5 МГц
     * 16 = 1.25 МГц
     */
    #define SPI_DIVIDER 2

    #if SPI_DIVIDER == 2
        SPCR = (1u << SPE) | (1u << MSTR);
        SPSR = (1u << SPI2X);
    #elif SPI_DIVIDER == 4
        SPCR = (1u << SPE) | (1u << MSTR);
        SPSR = 0;
    #elif SPI_DIVIDER == 8
        SPCR = (1u << SPE) | (1u << MSTR) | (1u << SPR0);
        SPSR = (1u << SPI2X);
    #elif SPI_DIVIDER == 16
        SPCR = (1u << SPE) | (1u << MSTR) | (1u << SPR0);
        SPSR = 0;
    #else
        #error "Недопустимый SPI_DIVIDER! Используй 2, 4, 8 или 16."
    #endif
}

static inline void spi_send(uint8_t data)
{
    SPDR = data;
    while (!(SPSR & (1u << SPIF))) {
        // wait 
    }
}

// * --------------------------------------------------------------------------
// * Backlight PWM on PD6 / OC2B.
// * Fast PWM, non-inverting, prescaler 8:
// * 20 MHz / (8 * 256) = 9765.625 Hz.
// * -------------------------------------------------------------------------- 

static void backlight_init(uint8_t brightness) {
    DDRD  |= (1u << PD6);
    //OCR2B  = brightness;      // 0 = корректный LOW в Phase Correct
    OCR2B  = 0;
    TCCR2A &= ~(1 << COM2B1);       // стоп
}

// --------------------------------------------------------------------------
// * ILI9341 command helpers.
// * CS remains low for the command and all of its parameter bytes.
// * -------------------------------------------------------------------------- 

static void tft_write_cmd(uint8_t cmd)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_CS_HIGH();
}

static void tft_write_reg1(uint8_t cmd, uint8_t a)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_DC_DATA();
    spi_send(a);
    TFT_CS_HIGH();
}

static void tft_write_reg2(uint8_t cmd, uint8_t a, uint8_t b)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_DC_DATA();
    spi_send(a);
    spi_send(b);
    TFT_CS_HIGH();
}

static void tft_write_reg3(uint8_t cmd, uint8_t a, uint8_t b, uint8_t c)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_DC_DATA();
    spi_send(a);
    spi_send(b);
    spi_send(c);
    TFT_CS_HIGH();
}

static void tft_write_reg4(uint8_t cmd, uint8_t a, uint8_t b,
                           uint8_t c, uint8_t d)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_DC_DATA();
    spi_send(a);
    spi_send(b);
    spi_send(c);
    spi_send(d);
    TFT_CS_HIGH();
}

static void tft_write_reg5(uint8_t cmd, uint8_t a, uint8_t b,
                           uint8_t c, uint8_t d, uint8_t e)
{
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(cmd);
    TFT_DC_DATA();
    spi_send(a);
    spi_send(b);
    spi_send(c);
    spi_send(d);
    spi_send(e);
    TFT_CS_HIGH();
}

// * --------------------------------------------------------------------------
// * ILI9341 initialization.
// * This is a conventional ILI9341 power/gamma/pixel-format sequence.
// * -------------------------------------------------------------------------- 

static void tft_init_sequence(void)
{
    tft_write_cmd(0x01);          // Software reset 
    _delay_ms(5);

    tft_write_reg3(0xCF, 0x00, 0xC1, 0x30); // Power control B
    tft_write_reg4(0xED, 0x64, 0x03, 0x12, 0x81);
    tft_write_reg3(0xE8, 0x85, 0x00, 0x78);
    tft_write_reg5(0xCB, 0x39, 0x2C, 0x00, 0x34, 0x02);
    tft_write_reg1(0xF7, 0x20);
    tft_write_reg2(0xEA, 0x00, 0x00);

    tft_write_reg1(0xC0, 0x23);   // Power control 1 
    tft_write_reg1(0xC1, 0x10);   // Power control 2 
    tft_write_reg2(0xC5, 0x3E, 0x28);
    tft_write_reg1(0xC7, 0x86);

    tft_write_reg1(0x3A, 0x55);   // RGB565 
    tft_write_reg2(0xB1, 0x00, 0x18);
    tft_write_reg3(0xB6, 0x08, 0x82, 0x27);

    tft_write_reg1(0xF2, 0x00);
    tft_write_reg1(0x26, 0x01);

    // Positive gamma correction 
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(0xE0);
    TFT_DC_DATA();
    spi_send(0x0F); spi_send(0x31); spi_send(0x2B);
    spi_send(0x0C); spi_send(0x0E); spi_send(0x08);
    spi_send(0x4E); spi_send(0xF1); spi_send(0x37);
    spi_send(0x07); spi_send(0x10); spi_send(0x03);
    spi_send(0x0E); spi_send(0x09); spi_send(0x00);
    TFT_CS_HIGH();

    // Negative gamma correction 
    TFT_CS_LOW();
    TFT_DC_CMD();
    spi_send(0xE1);
    TFT_DC_DATA();
    spi_send(0x00); spi_send(0x0E); spi_send(0x14);
    spi_send(0x03); spi_send(0x11); spi_send(0x07);
    spi_send(0x31); spi_send(0xC1); spi_send(0x48);
    spi_send(0x08); spi_send(0x0F); spi_send(0x0C);
    spi_send(0x31); spi_send(0x36); spi_send(0x0F);
    TFT_CS_HIGH();

    tft_write_cmd(0x11);          // Sleep out 
    _delay_ms(120);

    tft_write_cmd(0x29);          // Display on 
    _delay_ms(20);
}

// * --------------------------------------------------------------------------
// * Address window and solid fill.
// * Coordinates are inclusive.
// * -------------------------------------------------------------------------- 

static void tft_set_window(uint16_t x0, uint16_t y0,
                           uint16_t x1, uint16_t y1)
{
    TFT_CS_LOW();

    TFT_DC_CMD();
    spi_send(0x2A);               // Column address set 
    TFT_DC_DATA();
    spi_send((uint8_t)(x0 >> 8));
    spi_send((uint8_t)x0);
    spi_send((uint8_t)(x1 >> 8));
    spi_send((uint8_t)x1);

    TFT_DC_CMD();
    spi_send(0x2B);               // Page address set 
    TFT_DC_DATA();
    spi_send((uint8_t)(y0 >> 8));
    spi_send((uint8_t)y0);
    spi_send((uint8_t)(y1 >> 8));
    spi_send((uint8_t)y1);

    TFT_DC_CMD();
    spi_send(0x2C);               // Memory write 
    TFT_DC_DATA();
}

static void tft_fill_screen(uint16_t color)
{
    uint32_t pixels = (uint32_t)TFT_WIDTH * (uint32_t)TFT_HEIGHT;
    uint16_t guard  = 0;

    tft_set_window(0, 0, TFT_WIDTH - 1, TFT_HEIGHT - 1);
    while (pixels--) {
        spi_send((uint8_t)(color >> 8));
        spi_send((uint8_t)color);
        if (++guard >= 1600) { guard = 0; wdt_reset(); }
    }
    TFT_CS_HIGH();
    wdt_reset();
}

#ifdef DEBUG_MODE
void oled_test_panel(void)
{
    uint32_t i;
    uint16_t guard;

    // 1. Вся панель — белая 
    tft_set_window(0, 0, TFT_WIDTH - 1, TFT_HEIGHT - 1);
    guard = 0;
    for (i = 0; i < (uint32_t)TFT_WIDTH * (uint32_t)TFT_HEIGHT; i++) {
        spi_send(0xFF); spi_send(0xFF);
        if (++guard >= 1600) { guard = 0; wdt_reset(); }
    }
    TFT_CS_HIGH();
    wdt_reset();

    // 2. Правые 80 px — красные 
    tft_set_window(240, 0, TFT_WIDTH - 1, TFT_HEIGHT - 1);
    guard = 0;
    for (i = 0; i < 80UL * (uint32_t)TFT_HEIGHT; i++) {
        spi_send(0xF8); spi_send(0x00);
        if (++guard >= 1600) { guard = 0; wdt_reset(); }
    }
    TFT_CS_HIGH();
    wdt_reset();
}

void oled_test_colors(void)
{
    static const uint16_t colors[8] = {
        0xF800, // red     
        0xFD20, // orange  
        0xFFE0, // yellow  
        0x07E0, // green   
        0x07FF, // cyan    
        0x001F, // blue    
        0xF81F, // magenta 
        0xFFFF  // white   
    };
    uint8_t band, x;
    uint32_t y, guard;

    for (band = 0; band < 8; band++) {
        uint16_t x0 = (uint16_t)band * 40u;
        tft_set_window(x0, 0, x0 + 39u, TFT_HEIGHT - 1);
        guard = 0;
        for (y = 0; y < (uint32_t)TFT_HEIGHT; y++) {
            for (x = 0; x < 40; x++) {
                spi_send((uint8_t)(colors[band] >> 8));
                spi_send((uint8_t)(colors[band] & 0xFF));
                if (++guard >= 1600) { guard = 0; wdt_reset(); }
            }
        }
        TFT_CS_HIGH();
    }
}

void oled_test_corners(void)
{
    uint32_t i;

    // Левый верх (0..159, 0..119) — красный 
    tft_set_window(0, 0, 159, 119);
    for (i = 0; i < 160UL * 120UL; i++) {
        spi_send(0xF8); spi_send(0x00);
        if ((i & 0x3FF) == 0) wdt_reset();
    }
    TFT_CS_HIGH();

    // Правый верх (160..319, 0..119) — зелёный 
    tft_set_window(160, 0, 319, 119);
    for (i = 0; i < 160UL * 120UL; i++) {
        spi_send(0x07); spi_send(0xE0);
        if ((i & 0x3FF) == 0) wdt_reset();
    }
    TFT_CS_HIGH();

    // Левый низ (0..159, 120..239) — синий 
    tft_set_window(0, 120, 159, 239);
    for (i = 0; i < 160UL * 120UL; i++) {
        spi_send(0x00); spi_send(0x1F);
        if ((i & 0x3FF) == 0) wdt_reset();
    }
    TFT_CS_HIGH();

    // Правый низ (160..319, 120..239) — белый 
    tft_set_window(160, 120, 319, 239);
    for (i = 0; i < 160UL * 120UL; i++) {
        spi_send(0xFF); spi_send(0xFF);
        if ((i & 0x3FF) == 0) wdt_reset();
    }
    TFT_CS_HIGH();
    wdt_reset();
}
#endif
// * --------------------------------------------------------------------------
// * Public API - kept compatible with the old SSD1309 drawing layer.
// * -------------------------------------------------------------------------- 

void oled_init(uint8_t brightness, uint8_t rotation)
{
    (void)rotation; // This build is intentionally fixed to landscape. 

    spi_init();
  
    // Backlight starts off while the controller is initialized. 
    backlight_init(0);

    TFT_CS_HIGH();
    TFT_DC_DATA();

    // Hardware reset 
    TFT_RST_HIGH();
    _delay_ms(5);
    TFT_RST_LOW();
    _delay_ms(20);
    TFT_RST_HIGH();
    _delay_ms(120);

    tft_init_sequence();

    // Оставил классические ILI9341 и добавил ST7789 (0x60, 0xA0, 0xC0)
    static const uint8_t madctl_vals[8] = {0x28, 0x68, 0xE8, 0xA8, 0x60, 0xA0, 0xC0, 0x00};
    tft_write_reg1(0x36, madctl_vals[rotation & 7]);

    // Clear the entire physical panel, including margins. 
    wdt_reset();              // ← добавить перед длинной заливкой 
    tft_fill_screen(COLOR_OFF);
    wdt_reset();              // ← и после 

    oled_clear_buffer();
    oled_send_buffer();

    TFT_BL(brightness);
}

void oled_set_contrast(uint8_t contrast)
{
    // Kept for API compatibility: on TFT this controls backlight PWM. 
    TFT_BL(contrast);
}

void oled_clear_buffer(void)
{
    uint16_t i;

    for (i = 0; i < DATA_BUFFER_SIZE; i++) {
        DataBuffer[i] = 0;
    }
}

uint8_t oled_ready(void)
{
    // ILI9341 SPI interface has no readback in this driver. 
    return 1;
}

void oled_send_buffer(void) {
    /*
     * Масштаб в десятых долях:
     * 20 = 2.0, 21 = 2.1, 25 = 2.5
     * (При 2.5 картинка займет всю ширину экрана: 320px)
     */
    #define SCALE_X10 25   // <-- МЕНЯЙ ЗДЕСЬ (попробуй 21, 22, 24 или 25)

    /*
     * Сдвиг изображения по вертикали, в физических пикселях.
     * Положительное значение = поднять картинку ВВЕРХ.
     * Отрицательное       = опустить вниз.
     */
    #define OFFSET_Y_UP  10     // <-- ПОДБИРАЙ ЗДЕСЬ

    uint16_t win_w = ((uint32_t)OLED_WIDTH  * SCALE_X10) / 10;
    uint16_t win_h = ((uint32_t)OLED_HEIGHT * SCALE_X10) / 10;

    if (win_w > TFT_WIDTH)  win_w = TFT_WIDTH;
    if (win_h > TFT_HEIGHT) win_h = TFT_HEIGHT;

    // Центрирование по X (как было)
    uint16_t off_x = (TFT_WIDTH - win_w) / 2;

    // Центрирование по Y + сдвиг вверх
    int16_t  off_y_signed = (int16_t)((TFT_HEIGHT - win_h) / 2) - OFFSET_Y_UP;
    if (off_y_signed < 0) off_y_signed = 0;
    uint16_t off_y = (uint16_t)off_y_signed;

    tft_set_window(off_x, off_y, off_x + win_w - 1, off_y + win_h - 1);

    // ... (дальше всё без изменений — цикл с зеркалом и масштабом)
    uint16_t guard = 0;
    uint16_t step_y = ((uint32_t)OLED_HEIGHT << 8) / win_h;
    uint16_t step_x = ((uint32_t)OLED_WIDTH  << 8) / win_w;
    uint16_t acc_y  = 0;

    for (uint16_t dst_y = 0; dst_y < win_h; dst_y++) {
        uint8_t src_y = acc_y >> 8;
        acc_y += step_y;

        uint8_t page = src_y >> 3;
        uint8_t mask = 1u << (src_y & 7u);
        uint16_t base = (uint16_t)page * OLED_WIDTH;

        uint16_t acc_x = 0;
        for (uint16_t dst_x = 0; dst_x < win_w; dst_x++) {

            // ✅ Зеркало ВЫЧИСЛЯЕМ СРАЗУ, проверяем зону по нему же:
            uint8_t buf_x = acc_x >> 8;
            acc_x += step_x;

            uint8_t buf_x_mirrored = OLED_WIDTH - 1u - buf_x;

            uint8_t in_alarm = 0;
            uint8_t zone_count = AlarmZoneCount;
            if (zone_count > MAX_ALARM_ZONES) zone_count = MAX_ALARM_ZONES;
            
            if (zone_count > 0) {
                for (uint8_t z = 0; z < zone_count; z++) {
                    if (buf_x_mirrored >= AlarmZones[z].x &&
                        buf_x_mirrored < (uint16_t)AlarmZones[z].x + AlarmZones[z].w &&
                        src_y >= AlarmZones[z].y &&
                        src_y < (uint16_t)AlarmZones[z].y + AlarmZones[z].h) {
                        in_alarm = 1;
                        break;
                    }
                }
            }

            uint8_t pixel = (DataBuffer[base + buf_x_mirrored] & mask) ? 1 : 0;

            // Проверяем цветные зоны (курсор, подсветка и т.п.)
            uint8_t in_color = 0;
            uint16_t custom_color = 0;
            if (ColorZoneCount > 0) {
                for (uint8_t c = 0; c < ColorZoneCount; c++) {
                    if (buf_x_mirrored >= ColorZones[c].x &&
                        buf_x_mirrored < (uint16_t)ColorZones[c].x + ColorZones[c].w &&
                        src_y >= ColorZones[c].y &&
                        src_y < (uint16_t)ColorZones[c].y + ColorZones[c].h) {
                        in_color = 1;
                        custom_color = ColorZones[c].color;
                        break;
                    }
                }
            }

            // 3. Выбираем цвет
            uint16_t color;
            
            // КРИТИЧЕСКАЯ ОШИБКА (Масло или Ручник)
            uint8_t critical_alarm = 0;
            if (OilPressureAlarm || BK.HandbrakeAlarm) {
                critical_alarm = 1;
            }

            if (critical_alarm) {
                if (pixel) {
                    // Иконка и текст пульсируют (белый -> красный -> белый)
                    color = AlarmFlashState ? 0xFFFF : 0xF800; 
                } else {
                    // Красный фон горит постоянно
                    color = 0xF800; 
                }
            } else if (in_color) {
                // Цветная зона (курсор меню и т.п.) — приоритет над обычными пикселями
                color = custom_color;
            } else if (in_alarm && AlarmFlashState) {
                // Обычная авария: красный фон, белый текст
                color = pixel ? 0xFFFF : 0xF800;
            } else {
                // Обычный вид
                color = pixel ? COLOR_ON : COLOR_OFF;
            }

            spi_send((uint8_t)(color >> 8));
            spi_send((uint8_t)color);
            if (++guard >= 1600) { guard = 0; wdt_reset(); }
        }
    }

    color_reset();   // очищаем цветные зоны
    alarm_reset();   // очищаем список зон на следующий кадр
    TFT_CS_HIGH();
}

void oled_draw_mode(uint8_t mode)
{
    DrawMode = mode;
}

void oled_set_clip_window(uint8_t x0, uint8_t y0,
                          uint8_t x1, uint8_t y1)
{
    Xmin = x0;
    Ymin = y0;
    Xmax = x1;
    Ymax = y1;
}

void oled_disable_clip_window(void)
{
    Xmin = 0;
    Ymin = 0;
    Xmax = OLED_WIDTH - 1;
    Ymax = OLED_HEIGHT - 1;
}

void oled_draw_pixel(uint8_t x, uint8_t y)
{
    uint16_t byte_number;
    uint8_t bit_mask;

    if (x < Xmin || x > Xmax || y < Ymin || y > Ymax) {
        return;
    }

    byte_number = ((uint16_t)(y >> 3) * OLED_WIDTH) + x;
    if (byte_number >= DATA_BUFFER_SIZE) {
        return;
    }

    bit_mask = (uint8_t)(1u << (y & 7));

    switch (DrawMode) {
        case 0:
            DataBuffer[byte_number] |= bit_mask;
            break;

        case 1:
            DataBuffer[byte_number] ^= bit_mask;
            break;

        case 2:
            DataBuffer[byte_number] &= (uint8_t)~bit_mask;
            break;

        default:
            break;
    }
}

void oled_draw_h_line(uint8_t x, uint8_t y, uint8_t length)
{
    uint16_t i;

    for (i = 0; i < length; i++) {
        uint16_t px = (uint16_t)x + i;
        if (px < 256u) {
            oled_draw_pixel((uint8_t)px, y);
        }
    }
}

void oled_draw_v_line(uint8_t x, uint8_t y, uint8_t length)
{
    uint16_t i;

    for (i = 0; i < length; i++) {
        uint16_t py = (uint16_t)y + i;
        if (py < 256u) {
            oled_draw_pixel(x, (uint8_t)py);
        }
    }
}

void oled_draw_box(uint8_t x, uint8_t y, uint8_t w,
                   uint8_t h, uint8_t mode)
{
    uint8_t previous_mode = DrawMode;
    uint16_t i;

    DrawMode = mode;

    for (i = 0; i < h; i++) {
        uint16_t py = (uint16_t)y + i;
        if (py < 256u) {
            oled_draw_h_line(x, (uint8_t)py, w);
        }
    }

    DrawMode = previous_mode;
}

void oled_draw_frame(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    if (w > 1) {
        oled_draw_h_line(x, y, w);

        if (h > 1) {
            uint16_t bottom = (uint16_t)y + h - 1u;
            if (bottom < 256u) {
                oled_draw_h_line(x, (uint8_t)bottom, w);
            }
        }
    }

    if (h > 2) {
        oled_draw_v_line(x, (uint8_t)(y + 1u), (uint8_t)(h - 2u));

        if (w > 1) {
            uint16_t right = (uint16_t)x + w - 1u;
            if (right < 256u) {
                oled_draw_v_line((uint8_t)right,
                                 (uint8_t)(y + 1u),
                                 (uint8_t)(h - 2u));
            }
        }
    }
}

void oled_draw_xbmp(uint8_t x, uint8_t y,
                    const uint8_t *xbm, uint8_t w, uint8_t h)
{
    uint8_t bytes_per_line = (uint8_t)((w + 7u) >> 3);
    uint8_t row;
    uint8_t k;

    for (row = 0; row < h; row++) {
        for (k = 0; k < bytes_per_line; k++) {
            uint8_t mask = 1;
            uint8_t bit;

            for (bit = 0; bit < 8; bit++) {
                uint16_t px = (uint16_t)k * 8u + bit;

                if (px < w) {
                    px += x;

                    // Preserve legacy horizontal wrap behaviour. 
                    if (px >= OLED_WIDTH) {
                        px -= OLED_WIDTH;
                    }

                    if (pgm_read_byte(xbm + k) & mask) {
                        oled_draw_pixel((uint8_t)px, y);
                    }
                }

                mask <<= 1;
            }
        }

        xbm += bytes_per_line;

        if (y == 255u) {
            return;
        }

        y++;
        if (y >= OLED_HEIGHT) {
            return;
        }
    }
}

void oled_set_font(const uint8_t *font_name)
{
    FontFirstSymbol  = pgm_read_byte(font_name);
    FontSymbolsCount = pgm_read_byte(font_name + 1);
    FontHeight       = pgm_read_byte(font_name + 2);
    FontSpace        = pgm_read_byte(font_name + 3);
    Font = font_name + 4;
}

uint8_t oled_print_char(uint8_t x, uint8_t y, char symbol)
{
    const uint8_t *char_array = Font;
    uint8_t index;

    symbol = char_shift(symbol);

    if ((uint8_t)symbol < FontFirstSymbol ||
        (uint8_t)symbol >= (uint16_t)FontFirstSymbol + FontSymbolsCount) {
        return 0;
    }

    index = (uint8_t)symbol - FontFirstSymbol;

    while (index--) {
        uint8_t char_width = pgm_read_byte(char_array);
        char_array += (uint16_t)(((char_width + 7u) >> 3) * FontHeight) + 1u;
    }

    {
        uint8_t char_width = pgm_read_byte(char_array);
        oled_draw_xbmp(x, y, char_array + 1, char_width, FontHeight);
        return char_width;
    }
}

uint8_t oled_get_char_width(char symbol)
{
    const uint8_t *char_array = Font;
    uint8_t index;

    symbol = char_shift(symbol);

    if ((uint8_t)symbol < FontFirstSymbol ||
        (uint8_t)symbol >= (uint16_t)FontFirstSymbol + FontSymbolsCount) {
        return 0;
    }

    index = (uint8_t)symbol - FontFirstSymbol;

    while (index--) {
        uint8_t char_width = pgm_read_byte(char_array);
        char_array += (uint16_t)(((char_width + 7u) >> 3) * FontHeight) + 1u;
    }

    return pgm_read_byte(char_array);
}

void oled_print_string(uint8_t x, uint8_t y,
                       char *string, uint8_t msg_size)
{
    uint8_t delta_x = 0;
    uint8_t i;

    for (i = 0; i < msg_size; i++) {
        uint8_t width = oled_print_char((uint8_t)(x + delta_x),
                                        y, string[i]);

        if (width) {
            delta_x = (uint8_t)(delta_x + width + FontSpace);
        }
    }
}

void oled_print_string_f(uint8_t x, uint8_t y,
                         const char *string, uint8_t msg_size)
{
    uint8_t delta_x = 0;
    uint8_t i;

    for (i = 0; i < msg_size; i++) {
        char symbol = (char)pgm_read_byte(string + i);
        uint8_t width = oled_print_char((uint8_t)(x + delta_x),
                                        y, symbol);

        if (width) {
            delta_x = (uint8_t)(delta_x + width + FontSpace);
        }
    }
}

char char_shift(char symbol)
{
    switch (symbol) {
        case '+': symbol = 0x3A; break;
        case '-': symbol = 0x3B; break;
        case '.': symbol = 0x3C; break;
        case ' ': symbol = 0x3D; break;
        case '_': symbol = 0x3E; break;
        default: break;
    }

    if ((uint8_t)symbol > 64u) {
        symbol = (char)((uint8_t)symbol - 2u);
    }

    return symbol;
}


