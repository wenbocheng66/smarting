/**
  ******************************************************************************
  * @file    bsp_ili9341_lcd.c
  * @brief   Minimal ILI9341 (FSMC 8080 16-bit) driver for Fire F103 ZhinanZhe
  ******************************************************************************
  */
#include "bsp_ili9341_lcd.h"
#include "fonts.h"
#include "cn_font.h"
#include <stddef.h>

uint16_t LCD_X_LENGTH = ILI9341_LESS_PIXEL;
uint16_t LCD_Y_LENGTH = ILI9341_MORE_PIXEL;

static sFONT *current_font = &Font8x16;
static uint16_t text_color = BLACK;
static uint16_t back_color = WHITE;

static void ILI9341_Delay( __IO uint32_t n )
{
    for ( ; n != 0u; n-- ) {
    }
}

static void ILI9341_Write_Cmd( uint16_t cmd )
{
    *( __IO uint16_t * ) FSMC_ADDR_LCD_CMD = cmd;
}

static void ILI9341_Write_Data( uint16_t data )
{
    *( __IO uint16_t * ) FSMC_ADDR_LCD_DATA = data;
}

/* -------------------- GPIO / FSMC -------------------- */
static void ILI9341_GPIO_Config( void )
{
    GPIO_InitTypeDef gpio;

    RCC_AHBPeriphClockCmd( RCC_AHBPeriph_FSMC, ENABLE );
    RCC_APB2PeriphClockCmd( ILI9341_CS_CLK | ILI9341_DC_CLK |
                            ILI9341_WR_CLK | ILI9341_RD_CLK |
                            ILI9341_RST_CLK | ILI9341_BK_CLK |
                            RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE, ENABLE );

    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;

    /* FSMC D0-D15: PD14,PD15,PD0,PD1, PE7..PE15, PD8,PD9,PD10 */
    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_8 |
                    GPIO_Pin_9 | GPIO_Pin_10 | GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_Init( GPIOD, &gpio );

    gpio.GPIO_Pin = GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 |
                    GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_Init( GPIOE, &gpio );

    /* Control lines: NE1 / A16 / NWE / NOE */
    gpio.GPIO_Pin = ILI9341_CS_PIN;
    GPIO_Init( ILI9341_CS_PORT, &gpio );
    gpio.GPIO_Pin = ILI9341_DC_PIN;
    GPIO_Init( ILI9341_DC_PORT, &gpio );
    gpio.GPIO_Pin = ILI9341_WR_PIN;
    GPIO_Init( ILI9341_WR_PORT, &gpio );
    gpio.GPIO_Pin = ILI9341_RD_PIN;
    GPIO_Init( ILI9341_RD_PORT, &gpio );

    /* Reset and backlight (active low) */
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Pin  = ILI9341_RST_PIN;
    GPIO_Init( ILI9341_RST_PORT, &gpio );
    gpio.GPIO_Pin = ILI9341_BK_PIN;
    GPIO_Init( ILI9341_BK_PORT, &gpio );

    GPIO_SetBits( ILI9341_RST_PORT, ILI9341_RST_PIN );
    GPIO_ResetBits( ILI9341_BK_PORT, ILI9341_BK_PIN ); /* backlight on */
}

static void ILI9341_FSMC_Config( void )
{
    FSMC_NORSRAMInitTypeDef  init;
    FSMC_NORSRAMTimingInitTypeDef timing;

    timing.FSMC_AddressSetupTime      = 0x01;
    timing.FSMC_AddressHoldTime       = 0x00;
    timing.FSMC_DataSetupTime         = 0x04;
    timing.FSMC_BusTurnAroundDuration = 0x00;
    timing.FSMC_CLKDivision           = 0x00;
    timing.FSMC_DataLatency           = 0x00;
    timing.FSMC_AccessMode            = FSMC_AccessMode_B;

    init.FSMC_Bank                  = FSMC_BANK_LCD;
    init.FSMC_DataAddressMux        = FSMC_DataAddressMux_Disable;
    init.FSMC_MemoryType            = FSMC_MemoryType_NOR;
    init.FSMC_MemoryDataWidth       = FSMC_MemoryDataWidth_16b;
    init.FSMC_BurstAccessMode       = FSMC_BurstAccessMode_Disable;
    init.FSMC_WaitSignalPolarity    = FSMC_WaitSignalPolarity_Low;
    init.FSMC_WrapMode              = FSMC_WrapMode_Disable;
    init.FSMC_WaitSignalActive      = FSMC_WaitSignalActive_BeforeWaitState;
    init.FSMC_WriteOperation        = FSMC_WriteOperation_Enable;
    init.FSMC_WaitSignal            = FSMC_WaitSignal_Disable;
    init.FSMC_ExtendedMode          = FSMC_ExtendedMode_Disable;
    init.FSMC_WriteBurst            = FSMC_WriteBurst_Disable;
    init.FSMC_ReadWriteTimingStruct = &timing;
    init.FSMC_WriteTimingStruct     = &timing;

    FSMC_NORSRAMInit( &init );
    FSMC_NORSRAMCmd( FSMC_BANK_LCD, ENABLE );
}

void ILI9341_BackLed_Control( FunctionalState state )
{
    if ( state == ENABLE ) {
        GPIO_ResetBits( ILI9341_BK_PORT, ILI9341_BK_PIN );
    } else {
        GPIO_SetBits( ILI9341_BK_PORT, ILI9341_BK_PIN );
    }
}

static void ILI9341_Rst( void )
{
    GPIO_ResetBits( ILI9341_RST_PORT, ILI9341_RST_PIN );
    ILI9341_Delay( 0xAFFF );
    GPIO_SetBits( ILI9341_RST_PORT, ILI9341_RST_PIN );
    ILI9341_Delay( 0xAFFF );
}

/* -------------------- register init -------------------- */
static void ILI9341_REG_Config( void )
{
    ILI9341_Write_Cmd( 0xCF );
    ILI9341_Write_Data( 0x00 ); ILI9341_Write_Data( 0x81 ); ILI9341_Write_Data( 0x30 );

    ILI9341_Write_Cmd( 0xED );
    ILI9341_Write_Data( 0x64 ); ILI9341_Write_Data( 0x03 );
    ILI9341_Write_Data( 0x12 ); ILI9341_Write_Data( 0x81 );

    ILI9341_Write_Cmd( 0xE8 );
    ILI9341_Write_Data( 0x85 ); ILI9341_Write_Data( 0x10 ); ILI9341_Write_Data( 0x78 );

    ILI9341_Write_Cmd( 0xCB );
    ILI9341_Write_Data( 0x39 ); ILI9341_Write_Data( 0x2C ); ILI9341_Write_Data( 0x00 );
    ILI9341_Write_Data( 0x34 ); ILI9341_Write_Data( 0x06 );

    ILI9341_Write_Cmd( 0xF7 );
    ILI9341_Write_Data( 0x20 );

    ILI9341_Write_Cmd( 0xEA );
    ILI9341_Write_Data( 0x00 ); ILI9341_Write_Data( 0x00 );

    ILI9341_Write_Cmd( 0xB1 );
    ILI9341_Write_Data( 0x00 ); ILI9341_Write_Data( 0x1B );

    ILI9341_Write_Cmd( 0xB6 );
    ILI9341_Write_Data( 0x0A ); ILI9341_Write_Data( 0xA2 );

    ILI9341_Write_Cmd( 0xC0 ); ILI9341_Write_Data( 0x35 );
    ILI9341_Write_Cmd( 0xC1 ); ILI9341_Write_Data( 0x11 );

    ILI9341_Write_Cmd( 0xC5 );
    ILI9341_Write_Data( 0x45 ); ILI9341_Write_Data( 0x45 );
    ILI9341_Write_Cmd( 0xC7 );
    ILI9341_Write_Data( 0xA2 );

    ILI9341_Write_Cmd( 0xF2 ); ILI9341_Write_Data( 0x00 );
    ILI9341_Write_Cmd( 0x26 ); ILI9341_Write_Data( 0x01 );

    ILI9341_Write_Cmd( 0xE0 );
    ILI9341_Write_Data( 0x0F ); ILI9341_Write_Data( 0x26 ); ILI9341_Write_Data( 0x24 );
    ILI9341_Write_Data( 0x0B ); ILI9341_Write_Data( 0x0E ); ILI9341_Write_Data( 0x09 );
    ILI9341_Write_Data( 0x54 ); ILI9341_Write_Data( 0xA8 ); ILI9341_Write_Data( 0x46 );
    ILI9341_Write_Data( 0x0C ); ILI9341_Write_Data( 0x17 ); ILI9341_Write_Data( 0x09 );
    ILI9341_Write_Data( 0x0F ); ILI9341_Write_Data( 0x07 ); ILI9341_Write_Data( 0x00 );

    ILI9341_Write_Cmd( 0xE1 );
    ILI9341_Write_Data( 0x00 ); ILI9341_Write_Data( 0x19 ); ILI9341_Write_Data( 0x1B );
    ILI9341_Write_Data( 0x04 ); ILI9341_Write_Data( 0x10 ); ILI9341_Write_Data( 0x07 );
    ILI9341_Write_Data( 0x2A ); ILI9341_Write_Data( 0x47 ); ILI9341_Write_Data( 0x39 );
    ILI9341_Write_Data( 0x03 ); ILI9341_Write_Data( 0x06 ); ILI9341_Write_Data( 0x06 );
    ILI9341_Write_Data( 0x30 ); ILI9341_Write_Data( 0x38 ); ILI9341_Write_Data( 0x0F );

    ILI9341_Write_Cmd( 0x3A ); ILI9341_Write_Data( 0x55 );  /* RGB565 */

    ILI9341_Write_Cmd( 0x11 );                 /* sleep out */
    ILI9341_Delay( 0xAFFF << 2 );
    ILI9341_Write_Cmd( 0x29 );                 /* display on */
}

void ILI9341_GramScan( uint8_t option )
{
    if ( option > 7u ) {
        return;
    }

    if ( ( option & 1u ) == 0u ) {
        LCD_X_LENGTH = ILI9341_LESS_PIXEL;
        LCD_Y_LENGTH = ILI9341_MORE_PIXEL;
    } else {
        LCD_X_LENGTH = ILI9341_MORE_PIXEL;
        LCD_Y_LENGTH = ILI9341_LESS_PIXEL;
    }

    ILI9341_Write_Cmd( 0x36 );
    ILI9341_Write_Data( ( uint16_t ) ( 0x08u | ( option << 5 ) ) );

    ILI9341_OpenWindow( 0, 0, LCD_X_LENGTH, LCD_Y_LENGTH );
    ILI9341_Write_Cmd( CMD_SetPixel );
}

void ILI9341_Init( void )
{
    ILI9341_GPIO_Config();
    ILI9341_FSMC_Config();
    ILI9341_BackLed_Control( ENABLE );   /* PD12 low = backlight ON */
    ILI9341_Rst();
    ILI9341_REG_Config();

    /* Portrait 240x320. MADCTL 0x08 = MY0/MX0/MV0 (BGR).
     * Standard scan 6 is 0xC8 (MY1/MX1/MV0); flipping MY and MX rotates
     * the panel 180 deg so text is upright on this board. MV stays 0. */
    LCD_X_LENGTH = ILI9341_LESS_PIXEL;   /* 240 */
    LCD_Y_LENGTH = ILI9341_MORE_PIXEL;   /* 320 */
    ILI9341_Write_Cmd( 0x36 );
    ILI9341_Write_Data( 0x08 );
    ILI9341_OpenWindow( 0, 0, LCD_X_LENGTH, LCD_Y_LENGTH );
    ILI9341_Write_Cmd( CMD_SetPixel );
}

/* -------------------- drawing -------------------- */
void ILI9341_OpenWindow( uint16_t x, uint16_t y, uint16_t width, uint16_t height )
{
    uint16_t x_end = x + width - 1u;
    uint16_t y_end = y + height - 1u;

    ILI9341_Write_Cmd( CMD_SetCoordinateX );
    ILI9341_Write_Data( x >> 8 );
    ILI9341_Write_Data( x & 0xFFu );
    ILI9341_Write_Data( x_end >> 8 );
    ILI9341_Write_Data( x_end & 0xFFu );

    ILI9341_Write_Cmd( CMD_SetCoordinateY );
    ILI9341_Write_Data( y >> 8 );
    ILI9341_Write_Data( y & 0xFFu );
    ILI9341_Write_Data( y_end >> 8 );
    ILI9341_Write_Data( y_end & 0xFFu );

    ILI9341_Write_Cmd( CMD_SetPixel );
}

void ILI9341_Clear( uint16_t x, uint16_t y, uint16_t width, uint16_t height )
{
    uint32_t i;
    uint32_t total = ( uint32_t ) width * height;

    ILI9341_OpenWindow( x, y, width, height );
    for ( i = 0u; i < total; i++ ) {
        ILI9341_Write_Data( back_color );
    }
}

void ILI9341_DispChar_EN( uint16_t x, uint16_t y, char c )
{
    uint16_t row, col;
    uint8_t index;
    uint16_t offset;

    if ( c < 0x20 || c > 0x7F ) {
        return;
    }
    if ( current_font != &Font8x16 ) {
        return;                 /* this minimal driver uses 8x16 only */
    }
    if ( ( x + current_font->width > LCD_X_LENGTH ) ||
         ( y + current_font->height > LCD_Y_LENGTH ) ) {
        return;
    }

    index = ( uint8_t ) ( c - 0x20 );
    offset = ( uint16_t ) index * current_font->height;

    ILI9341_OpenWindow( x, y, current_font->width, current_font->height );
    for ( row = 0u; row < current_font->height; row++ ) {
        uint8_t bits = current_font->table[ offset + row ];
        for ( col = 0u; col < current_font->width; col++ ) {
            if ( ( bits & ( 0x80u >> col ) ) != 0u ) {
                ILI9341_Write_Data( text_color );
            } else {
                ILI9341_Write_Data( back_color );
            }
        }
    }
}

void ILI9341_DispString_EN( uint16_t x, uint16_t y, const char *str )
{
    while ( ( *str != '\0' ) && ( x + current_font->width <= LCD_X_LENGTH ) ) {
        ILI9341_DispChar_EN( x, y, *str++ );
        x += current_font->width;
    }
}

/* Draw one 24x24 Chinese glyph: row-major, MSB first, 1=foreground. */
void ILI9341_DispCN_Char( uint16_t x, uint16_t y, const uint8_t *font )
{
    uint16_t row, col;

    if ( ( x + CN_FONT_WIDTH > LCD_X_LENGTH ) ||
         ( y + CN_FONT_HEIGHT > LCD_Y_LENGTH ) ) {
        return;
    }

    ILI9341_OpenWindow( x, y, CN_FONT_WIDTH, CN_FONT_HEIGHT );
    for ( row = 0u; row < CN_FONT_HEIGHT; row++ ) {
        for ( col = 0u; col < CN_FONT_WIDTH; col++ ) {
            uint8_t byte = font[ row * CN_FONT_BYTES_LINE + ( col / 8u ) ];
            if ( ( byte & ( 0x80u >> ( col % 8u ) ) ) != 0u ) {
                ILI9341_Write_Data( text_color );
            } else {
                ILI9341_Write_Data( back_color );
            }
        }
    }
}

/* Draw the fixed name string: index 0..5 = Xing Ming : Wen Bo Cheng. */
void ILI9341_DispName( uint16_t x, uint16_t y )
{
    uint16_t i;

    for ( i = 0u; i < 6u; i++ ) {
        ILI9341_DispCN_Char( x, y, CN_Name_Table[ i ] );
        x += CN_FONT_WIDTH + 2u;   /* 2-pixel gap between glyphs */
    }
}

void LCD_SetColors( uint16_t text, uint16_t back )
{
    text_color = text;
    back_color = back;
}

void LCD_SetFont( sFONT *font )
{
    if ( font != NULL ) {
        current_font = font;
    }
}

sFONT *LCD_GetFont( void )
{
    return current_font;
}
