#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

#define FONT5X7_WIDTH       5u
#define FONT5X7_HEIGHT      7u
#define FONT5X7_FIRST_CHAR  0x20u
#define FONT5X7_LAST_CHAR   0x7Eu

const uint8_t *font5x7_glyph(char ch);

#endif
