#ifndef __CN_FONT_H
#define __CN_FONT_H

#include "stm32f10x.h"

/* 24x24 dot-matrix Chinese font, row-major, MSB first, 1=foreground. */
#define CN_FONT_WIDTH       24u
#define CN_FONT_HEIGHT      24u
#define CN_FONT_BYTES_LINE  3u                 /* 24 pixels / 8 */
#define CN_FONT_SIZE        ( CN_FONT_HEIGHT * CN_FONT_BYTES_LINE )  /* 72 */

/* "姓名：温博承" : Xing Ming : Wen Bo Cheng */
extern const uint8_t CN_Name_Table[6][CN_FONT_SIZE];

#endif /* __CN_FONT_H */
