
// ILI9341 TFT (320x240), 4-wire SPI. Логический слой: 128x64 монохром.
#ifndef _OLED_H_
    #define _OLED_H_

    void oled_init(uint8_t brightness, uint8_t rotation);   // brightness 0..255, rotation 0..3
    void oled_clear_buffer(void);
    uint8_t oled_ready(void);
    void oled_send_buffer(void);

    void oled_draw_mode(uint8_t Mode);
    void oled_set_clip_window(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1);
    void oled_disable_clip_window(void);
    void oled_draw_pixel(uint8_t x, uint8_t y);
    void oled_draw_h_line(uint8_t x, uint8_t y, uint8_t l);
    void oled_draw_v_line(uint8_t x, uint8_t y, uint8_t l);
    void oled_draw_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t Mode);
    void oled_draw_frame(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
    void oled_draw_xbmp(uint8_t x, uint8_t y, const uint8_t* xbm, uint8_t w, uint8_t h);

    void oled_set_font(const uint8_t* FontName);
    const uint8_t* oled_get_char_array(char Symbol);
    uint8_t oled_print_char(uint8_t x, uint8_t y, char Symbol);
    void oled_print_string(uint8_t x, uint8_t y, char* String, uint8_t MsgSize);
    void oled_print_string_f(uint8_t x, uint8_t y, const char* String, uint8_t MsgSize);
    char char_shift(char Symbol);
    void oled_set_contrast(uint8_t contrast);   // теперь это яркость подсветки
    uint8_t oled_get_char_width(char Symbol);
	#ifdef DEBUG_MODE
	void oled_test_panel(void);
	void oled_test_colors(void);
	void oled_test_corners(void);
	#endif
    extern uint8_t FontHeight;
    extern uint8_t FontSpace;
    extern uint8_t DataBuffer[128 * 64 / 8];

#endif