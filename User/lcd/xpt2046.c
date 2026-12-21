/**
  ******************************************************************************
  * @file    xpt2046.c
  * @brief   XPT2046 resistive touch driver (software SPI), for FreeRTOS.
  * @note    Uses the Cortex-M3 DWT cycle counter for microsecond delays so
  *          SysTick stays owned by FreeRTOS. Touch is polled by a task, no
  *          interrupt, so it never conflicts with the key EXTI lines.
  *          Official Fire calibration coefficients (scan mode 2) are used to
  *          convert raw 12-bit ADC to 240x320 screen pixels.
  ******************************************************************************
  */
#include "xpt2046.h"
#include "bsp_ili9341_lcd.h"

/* Cortex-M3 DWT / CoreDebug registers (not in this old CMSIS file). */
#define DWT_CTRL_REG     ( *( volatile uint32_t * ) 0xE0001000UL )
#define DWT_CYCCNT_REG   ( *( volatile uint32_t * ) 0xE0001004UL )
#define DEMCR_REG        ( *( volatile uint32_t * ) 0xE000EDFCUL )
#define DEMCR_TRCENA     ( 1UL << 24 )
#define DWT_CYCCNTENA    ( 1UL << 0 )

#define XPT_CH_X         0x90u      /* read Y+ driven -> X position */
#define XPT_CH_Y         0xD0u      /* read X+ driven -> Y position */

static void XPT_Delay_us( uint32_t us )
{
    uint32_t start = DWT_CYCCNT_REG;
    uint32_t ticks = us * ( SystemCoreClock / 1000000u );

    while ( ( DWT_CYCCNT_REG - start ) < ticks ) {
    }
}

static void XPT_WriteByte( uint8_t byte )
{
    uint8_t i;

    XPT_MOSI_LOW();
    XPT_CLK_LOW();
    for ( i = 0u; i < 8u; i++ ) {
        if ( ( byte >> ( 7u - i ) ) & 0x01u ) {
            XPT_MOSI_HIGH();
        } else {
            XPT_MOSI_LOW();
        }
        XPT_Delay_us( 2u );
        XPT_CLK_HIGH();
        XPT_Delay_us( 2u );
        XPT_CLK_LOW();
    }
}

static uint16_t XPT_ReadWord( void )
{
    uint8_t i;
    uint16_t buf = 0u;

    XPT_MOSI_LOW();
    XPT_CLK_HIGH();
    XPT_Delay_us( 2u );
    for ( i = 0u; i < 12u; i++ ) {
        XPT_CLK_LOW();
        XPT_Delay_us( 2u );
        if ( XPT_MISO_READ() ) {
            buf |= ( uint16_t ) ( 1u << ( 11u - i ) );
        }
        XPT_CLK_HIGH();
        XPT_Delay_us( 2u );
    }
    return buf;
}

static uint16_t XPT_ReadADC( uint8_t channel )
{
    uint16_t value;

    XPT_CS_LOW();
    XPT_WriteByte( channel );
    value = XPT_ReadWord();
    XPT_CS_HIGH();
    return value;
}

void XPT2046_Init( void )
{
    GPIO_InitTypeDef gpio;

    /* Enable DWT cycle counter (idempotent; DHT11 also enables it). */
    DEMCR_REG |= DEMCR_TRCENA;
    DWT_CYCCNT_REG = 0u;
    DWT_CTRL_REG |= DWT_CYCCNTENA;

    RCC_APB2PeriphClockCmd( XPT_SPI_GPIO_CLK | XPT_PEN_GPIO_CLK, ENABLE );

    /* PENIRQ: floating input (module pulls low when touched). */
    gpio.GPIO_Pin  = XPT_PEN_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( XPT_PEN_PORT, &gpio );

    /* CS: output, idle high. */
    gpio.GPIO_Pin  = XPT_CS_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init( XPT_CS_PORT, &gpio );
    XPT_CS_HIGH();

    /* CLK, MOSI: push-pull output, idle low. */
    gpio.GPIO_Pin  = XPT_CLK_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init( XPT_CLK_PORT, &gpio );
    XPT_CLK_LOW();

    gpio.GPIO_Pin  = XPT_MOSI_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init( XPT_MOSI_PORT, &gpio );
    XPT_MOSI_LOW();

    /* MISO: input. */
    gpio.GPIO_Pin  = XPT_MISO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init( XPT_MISO_PORT, &gpio );
}

uint8_t XPT2046_Touched( void )
{
    return XPT_PEN_DOWN() ? 1u : 0u;
}

void XPT2046_ReadRaw( uint16_t *adx, uint16_t *ady )
{
    /* 3 samples, take the median-ish (middle value) to reject spikes. */
    uint16_t xs[ 3 ];
    uint16_t ys[ 3 ];
    uint8_t i, j;
    uint16_t tmp;

    for ( i = 0u; i < 3u; i++ ) {
        xs[ i ] = XPT_ReadADC( XPT_CH_X );
        ys[ i ] = XPT_ReadADC( XPT_CH_Y );
        XPT_Delay_us( 20u );
    }
    for ( i = 0u; i < 3u; i++ ) {
        for ( j = i + 1u; j < 3u; j++ ) {
            if ( xs[ i ] > xs[ j ] ) { tmp = xs[ i ]; xs[ i ] = xs[ j ]; xs[ j ] = tmp; }
            if ( ys[ i ] > ys[ j ] ) { tmp = ys[ i ]; ys[ i ] = ys[ j ]; ys[ j ] = tmp; }
        }
    }
    *adx = xs[ 1 ];
    *ady = ys[ 1 ];
}

uint8_t XPT2046_ReadXY( uint16_t *x, uint16_t *y )
{
    uint16_t adx, ady;
    float fx, fy;
    int32_t ix, iy;
    uint8_t pen = XPT_PEN_DOWN();

    /* Read raw ADC first. Untouched XPT2046 typically returns a value near
     * 0 or near 4095 (floating input); a real press gives a mid-range value.
     * Use BOTH PENIRQ and the ADC range so a missing/broken PENIRQ line does
     * not disable touch entirely. */
    XPT2046_ReadRaw( &adx, &ady );

    if ( !pen ) {
        if ( ( adx < XPT_AD_MIN ) || ( adx > XPT_AD_MAX ) ||
             ( ady < XPT_AD_MIN ) || ( ady > XPT_AD_MAX ) ) {
            return 0u;
        }
    }

    /* Official Fire calibration (scan mode 2), then map to display scan 0. */
    fx = 0.085958f * ( float ) adx - 0.001073f * ( float ) ady - 4.979353f;
    fy = -0.001750f * ( float ) adx + 0.065168f * ( float ) ady - 13.318824f;

    ix = ( int32_t ) fx;
    iy = ( int32_t ) fy;

    if ( ix < 0 ) { ix = 0; }
    if ( ix > 239 ) { ix = 239; }
    if ( iy < 0 ) { iy = 0; }
    if ( iy > 319 ) { iy = 319; }

#if XPT_INVERT_X
    ix = 239 - ix;
#endif
#if XPT_INVERT_Y
    iy = 319 - iy;
#endif
#if XPT_SWAP_XY
    { int32_t t = ix; ix = iy; iy = t; }
#endif

    *x = ( uint16_t ) ix;
    *y = ( uint16_t ) iy;
    return 1u;
}

void XPT2046_DebugRaw( uint16_t *adx, uint16_t *ady, uint8_t *pen )
{
    *pen = XPT_PEN_DOWN();
    XPT2046_ReadRaw( adx, ady );
}
