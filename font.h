#ifndef FONT_H
#define FONT_H

#include <stdint.h>

// Font function declarations
void font_init();
void font_cursor(int, int);
void font_print(const char*);
void font_text_color(uint16_t color);

#endif