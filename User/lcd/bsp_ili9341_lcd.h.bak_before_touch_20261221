#ifndef __BSP_ILI9341_LCD_H
#define __BSP_ILI9341_LCD_H

#include "stm32f10x.h"
#include "fonts.h"

/*
 * Fire STM32F103 "Zhinanzhe" 3.2inch TFT (ILI9341, FSMC 8080 16-bit).
 * Pin map verified against the official ZhinanZhe schematic and Fire docs:
 *   CMD  0x60000000 / DATA 0x60020000 (FSMC Bank1 NORSRAM1, A16 = DC)
 *   CS   PD7 (FSMC_NE1), DC PD11 (FSMC_A16), WR PD5, RD PD4
 *   RST  PE1, BK PD12 (active low: 0 = backlight ON)
 *   D0-D15: PD14,PD15,PD0,PD1, PE7..PE15, PD8,PD9,PD10
 */
#define FSMC_ADDR_LCD_CMD   ( ( uint32_t ) 0x60000000 )
#define FSMC_ADDR_LCD_DATA  ( ( uint32_t ) 0x60020000 )
#define FSMC_BANK_LCD       FSMC_Bank1_NORSRAM1

#define ILI9341_CS_CLK      RCC_APB2Periph_GPIOD
#define ILI9341_CS_PORT     GPIOD
#define ILI9341_CS_PIN      GPIO_Pin_7
#define ILI9341_DC_CLK      RCC_APB2Periph_GPIOD
#define ILI9341_DC_PORT     GPIOD
#define ILI9341_DC_PIN      GPIO_Pin_11
#define ILI9341_WR_CLK      RCC_APB2Periph_GPIOD
#define ILI9341_WR_PORT     GPIOD
#define ILI9341_WR_PIN      GPIO_Pin_5
#define ILI9341_RD_CLK      RCC_APB2Periph_GPIOD
#define ILI9341_RD_PORT     GPIOD
#define ILI9341_RD_PIN      GPIO_Pin_4
#define ILI9341_RST_CLK     RCC_APB2Periph_GPIOE
#define ILI9341_RST_PORT    GPIOE
#define ILI9341_RST_PIN     GPIO_Pin_1
#define ILI9341_BK_CLK      RCC_APB2Periph_GPIOD
#define ILI9341_BK_PORT     GPIOD
#define ILI9341_BK_PIN      GPIO_Pin_12

#define CMD_SetCoordinateX  0x2A
#define CMD_SetCoordinateY  0x2B
#define CMD_SetPixel        0x2C

#define ILI9341_LESS_PIXEL  240
#define ILI9341_MORE_PIXEL  320

#define WHITE   0xFFFF
#define BLACK   0x0000
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define CYAN    0x07FF
#define MAGENTA 0xF81F
#define YELLOW  0xFFE0

void ILI9341_Init( void );
void ILI9341_BackLed_Control( FunctionalState state );
void ILI9341_GramScan( uint8_t option );
void ILI9341_Clear( uint16_t x, uint16_t y, uint16_t width, uint16_t height );
void ILI9341_OpenWindow( uint16_t x, uint16_t y, uint16_t width, uint16_t height );
void ILI9341_DispChar_EN( uint16_t x, uint16_t y, char c );
void ILI9341_DispString_EN( uint16_t x, uint16_t y, const char *str );
void ILI9341_DispCN_Char( uint16_t x, uint16_t y, const uint8_t *font );
void ILI9341_DispName( uint16_t x, uint16_t y );
void LCD_SetColors( uint16_t text, uint16_t back );
void LCD_SetFont( sFONT *font );
sFONT *LCD_GetFont( void );

extern uint16_t LCD_X_LENGTH;
extern uint16_t LCD_Y_LENGTH;

#endif /* __BSP_ILI9341_LCD_H */
