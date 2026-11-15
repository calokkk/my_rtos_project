#ifndef __OLED_H
#define __OLED_H

void hal_oled_clear(void);
void hal_oled_show_char(uint8_t Line, uint8_t Column, char Char);
void hal_oled_show_string(uint8_t Line, uint8_t Column, char *String);
void hal_oled_show_num(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void hal_oled_show_signed_num(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void hal_oled_show_hex(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void hal_oled_show_bin(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);

#endif
