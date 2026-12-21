#ifndef __XPT2046_H
#define __XPT2046_H

#include "stm32f10x.h"

/* Fire STM32F103 "Zhinanzhe" resistive touch panel (XPT2046), software SPI.
 * Std-library pin map (matches this project, verified against official
 * ebf_stm32f103_zhinanzhe_std_code + schematic):
 *   PENIRQ=PE4, CS=PD13, CLK=PE0, MOSI=PE2, MISO=PE3.
 * NOTE: the HAL tutorial uses PF9/PF10/PG7/PF11/PF6 -- DO NOT use those here. */
#define XPT_PEN_GPIO_CLK      RCC_APB2Periph_GPIOE
#define XPT_PEN_PORT          GPIOE
#define XPT_PEN_PIN           GPIO_Pin_4

#define XPT_SPI_GPIO_CLK      ( RCC_APB2Periph_GPIOE | RCC_APB2Periph_GPIOD )
#define XPT_CS_PORT           GPIOD
#define XPT_CS_PIN            GPIO_Pin_13
#define XPT_CLK_PORT          GPIOE
#define XPT_CLK_PIN           GPIO_Pin_0
#define XPT_MOSI_PORT         GPIOE
#define XPT_MOSI_PIN          GPIO_Pin_2
#define XPT_MISO_PORT         GPIOE
#define XPT_MISO_PIN          GPIO_Pin_3

#define XPT_CS_LOW()          GPIO_ResetBits( XPT_CS_PORT, XPT_CS_PIN )
#define XPT_CS_HIGH()         GPIO_SetBits( XPT_CS_PORT, XPT_CS_PIN )
#define XPT_CLK_LOW()         GPIO_ResetBits( XPT_CLK_PORT, XPT_CLK_PIN )
#define XPT_CLK_HIGH()        GPIO_SetBits( XPT_CLK_PORT, XPT_CLK_PIN )
#define XPT_MOSI_LOW()        GPIO_ResetBits( XPT_MOSI_PORT, XPT_MOSI_PIN )
#define XPT_MOSI_HIGH()       GPIO_SetBits( XPT_MOSI_PORT, XPT_MOSI_PIN )
#define XPT_MISO_READ()       GPIO_ReadInputDataBit( XPT_MISO_PORT, XPT_MISO_PIN )
#define XPT_PEN_DOWN()        ( GPIO_ReadInputDataBit( XPT_PEN_PORT, XPT_PEN_PIN ) == 0 )

/* Coordinate-orientation tweak macros (change if touch buttons seem mirrored). */
#define XPT_INVERT_X          0       /* 0 = keep official orientation */
#define XPT_INVERT_Y          0
#define XPT_SWAP_XY           0

/* Raw-ADC validity window: a real press gives a mid-range value, while an
 * untouched panel floats near 0 or near 4095. Widen if presses go unnoticed. */
#define XPT_AD_MIN            150u
#define XPT_AD_MAX            3950u

void XPT2046_Init( void );
uint8_t XPT2046_Touched( void );
uint8_t XPT2046_ReadXY( uint16_t *x, uint16_t *y );
void XPT2046_ReadRaw( uint16_t *adx, uint16_t *ady );
void XPT2046_DebugRaw( uint16_t *adx, uint16_t *ady, uint8_t *pen );

#endif /* __XPT2046_H */
