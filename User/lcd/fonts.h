#ifndef __FONT_H
#define __FONT_H

#include "stm32f10x.h"

typedef struct
{
    const uint8_t *table;
    uint16_t width;
    uint16_t height;
} sFONT;

extern sFONT Font8x16;
extern sFONT Font16x24;
extern sFONT Font24x32;

#endif /* __FONT_H */
