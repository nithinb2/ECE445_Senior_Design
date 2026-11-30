#ifndef FONT_H
#define FONT_H

#include <stdint.h>

/* Column-major glyphs, LSB at the top. */
extern const uint8_t font5x7[95][5];          /* ASCII 32-126 */
extern const char    font10x20_chars[];       /* digits and . - + : space */
extern const uint8_t font10x20[][20];         /* 10 columns x 16 rows, ink in the top 13 */

#endif
