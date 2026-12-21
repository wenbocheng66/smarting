/**
  ******************************************************************************
  * @file    display.c
  * @brief   Two-page UI on ILI9341: page0 white/black (uptime + readings),
  *          page1 white/black (name). K1 or the two bottom touch buttons
  *          switch pages. Flicker-free: only redraw regions that changed.
  ******************************************************************************
  */
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "bsp_ili9341_lcd.h"
#include "display.h"

/* Row layout (y positions) on portrait 240x320 */
#define ROW_UPTIME_Y        24u
#define ROW_TIME_Y          56u
#define ROW_TEMP_Y          128u
#define ROW_HUMI_Y          168u
#define ROW_STEP_Y          208u         /* step count, below temperature/humidity */
#define ROW_NAME_Y          140u
#define ROW_H               24u          /* 8x16 font drawn in 24px-tall band */

static volatile uint8_t page_index = 0u;
static volatile uint8_t temp_int = 0u;
static volatile uint8_t temp_dec = 0u;
static volatile uint8_t temp_sign = 0u;
static volatile uint8_t humi_int = 0u;
static volatile uint8_t humi_dec = 0u;
static volatile uint32_t step_count = 0u;

/* Cache of last-drawn values: avoid any redraw when nothing changed */
static uint8_t  cache_page      = 0xFFu;   /* force first draw */
static uint32_t cache_sec       = 0xFFFFFFFFu;
static uint8_t  cache_temp_int  = 0xFFu;
static uint8_t  cache_temp_dec  = 0xFFu;
static uint8_t  cache_temp_sign = 0xFFu;
static uint8_t  cache_humi_int  = 0xFFu;
static uint8_t  cache_humi_dec  = 0xFFu;
static uint32_t cache_steps     = 0xFFFFFFFFu;

static void Clear_Row( uint16_t y, uint16_t h )
{
    ILI9341_Clear( 0, y, LCD_X_LENGTH, h );
}

static void Draw_Page0_Background( void )
{
    LCD_SetColors( BLACK, WHITE );
    ILI9341_Clear( 0, 0, LCD_X_LENGTH, LCD_Y_LENGTH );
    ILI9341_DispString_EN( 16, ROW_UPTIME_Y, "UPTIME" );
}

static void Draw_Time_Row( uint32_t secs )
{
    uint16_t hh = ( uint16_t ) ( secs / 3600u );
    uint16_t mm = ( uint16_t ) ( ( secs % 3600u ) / 60u );
    uint16_t ss = ( uint16_t ) ( secs % 60u );
    char line[ 16 ];

    LCD_SetColors( BLACK, WHITE );
    Clear_Row( ROW_TIME_Y, ROW_H );
    sprintf( line, "%02d:%02d:%02d", hh, mm, ss );
    ILI9341_DispString_EN( 16, ROW_TIME_Y, line );
}

static void Draw_Temp_Row( void )
{
    char line[ 32 ];

    LCD_SetColors( BLACK, WHITE );
    Clear_Row( ROW_TEMP_Y, ROW_H );
    sprintf( line, "TEMP %s%d.%dC",
             ( temp_sign != 0u ) ? "-" : "", temp_int, temp_dec );
    ILI9341_DispString_EN( 16, ROW_TEMP_Y, line );
}

static void Draw_Humi_Row( void )
{
    char line[ 32 ];

    LCD_SetColors( BLACK, WHITE );
    Clear_Row( ROW_HUMI_Y, ROW_H );
    sprintf( line, "HUMI %d.%d%%RH", humi_int, humi_dec );
    ILI9341_DispString_EN( 16, ROW_HUMI_Y, line );
}

static void Draw_Step_Row( void )
{
    char line[ 32 ];

    LCD_SetColors( BLACK, WHITE );
    Clear_Row( ROW_STEP_Y, ROW_H );
    sprintf( line, "STEPS %lu", ( unsigned long ) step_count );
    ILI9341_DispString_EN( 16, ROW_STEP_Y, line );
}

static void Draw_Page1( void )
{
    LCD_SetColors( BLACK, WHITE );
    ILI9341_Clear( 0, 0, LCD_X_LENGTH, LCD_Y_LENGTH );
    ILI9341_DispName( 43, ROW_NAME_Y );
}

void Display_Init( void )
{
    ILI9341_Init();
    LCD_SetFont( &Font8x16 );
    Draw_Page0_Background();
}

void Display_NextPage( void )
{
    page_index ^= 1u;
}

void Display_SetPage( uint8_t page )
{
    page_index = ( uint8_t ) ( page & 1u );
}

uint8_t Display_GetPage( void )
{
    return page_index;
}

void Display_SetReading( const DHT11_Data_TypeDef *data )
{
    temp_int  = data->temp_int;
    temp_dec  = data->temp_dec;
    temp_sign = data->temp_sign;
    humi_int  = data->humidity_int;
    humi_dec  = data->humidity_dec;
}

void Display_SetSteps( uint32_t steps )
{
    step_count = steps;
}

void Display_Task( void *pvParameters )
{
    ( void ) pvParameters;

    for ( ;; ) {
        uint32_t secs = xTaskGetTickCount() / configTICK_RATE_HZ;

        /* Page switched: one full repaint, then refresh all caches */
        if ( cache_page != page_index ) {
            if ( page_index == 0u ) {
                Draw_Page0_Background();
                Draw_Time_Row( secs );
                Draw_Temp_Row();
                Draw_Humi_Row();
                Draw_Step_Row();
            } else {
                Draw_Page1();
            }
            cache_page      = page_index;
            cache_sec       = secs;
            cache_temp_int  = temp_int;
            cache_temp_dec  = temp_dec;
            cache_temp_sign = temp_sign;
            cache_humi_int  = humi_int;
            cache_humi_dec  = humi_dec;
            cache_steps     = step_count;
        } else if ( page_index == 0u ) {
            /* Only repaint the rows whose value actually changed */
            if ( secs != cache_sec ) {
                Draw_Time_Row( secs );
                cache_sec = secs;
            }
            if ( ( temp_int != cache_temp_int ) ||
                 ( temp_dec != cache_temp_dec ) ||
                 ( temp_sign != cache_temp_sign ) ) {
                Draw_Temp_Row();
                cache_temp_int  = temp_int;
                cache_temp_dec  = temp_dec;
                cache_temp_sign = temp_sign;
            }
            if ( ( humi_int != cache_humi_int ) ||
                 ( humi_dec != cache_humi_dec ) ) {
                Draw_Humi_Row();
                cache_humi_int = humi_int;
                cache_humi_dec = humi_dec;
            }
            if ( step_count != cache_steps ) {
                Draw_Step_Row();
                cache_steps = step_count;
            }
        }
        /* page1 is static -> no repaint at all, zero flicker */

        vTaskDelay( pdMS_TO_TICKS( 100 ) );
    }
}
