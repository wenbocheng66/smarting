/**
  ******************************************************************************
  * @file    dht11.c
  * @brief   DHT11 one-wire driver, adapted for FreeRTOS.
  * @note    The original version used SysTick registers for microsecond delays.
  *          That conflicts with FreeRTOS, which owns SysTick. This version uses
  *          the Cortex-M3 DWT cycle counter instead, so SysTick is untouched.
  *          The 40-bit read window is protected by a FreeRTOS critical section.
  *
  *          Timing (DHT11 datasheet):
  *            start:   master pulls low >= 18ms, then releases 10-35us
  *            response: low ~83us + high ~87us
  *            bit:     54us low + 24us high (0) / 71us high (1)
  ******************************************************************************
  */
#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"

/* Cortex-M3 DWT / CoreDebug registers (not defined in this old CMSIS file). */
#define DWT_CTRL_REG   ( *( volatile uint32_t * ) 0xE0001000UL )
#define DWT_CYCCNT_REG ( *( volatile uint32_t * ) 0xE0001004UL )
#define DEMCR_REG      ( *( volatile uint32_t * ) 0xE000EDFCUL )
#define DEMCR_TRCENA   ( 1UL << 24 )
#define DWT_CYCCNTENA  ( 1UL << 0 )

/* -------------------- microsecond / millisecond delay -------------------- */
static void DHT11_Delay_us( uint32_t us )
{
    uint32_t start = DWT_CYCCNT_REG;
    uint32_t ticks = us * ( SystemCoreClock / 1000000u );

    while ( ( DWT_CYCCNT_REG - start ) < ticks ) {
    }
}

void DHT11_Delay_ms( uint16_t ms )
{
    while ( ms-- ) {
        DHT11_Delay_us( 1000u );
    }
}

/* -------------------- init -------------------- */
void DHT11_Init( void )
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* Enable DWT cycle counter; caller should wait 2s before the first read. */
    DEMCR_REG |= DEMCR_TRCENA;
    DWT_CYCCNT_REG = 0u;
    DWT_CTRL_REG |= DWT_CYCCNTENA;

    RCC_APB2PeriphClockCmd( DHT11_GPIO_CLK, ENABLE );

    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_OD;  /* open drain + pull-up */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( DHT11_GPIO_PORT, &GPIO_InitStructure );

    DHT11_DQ_OUT_HIGH();          /* release bus */
}

/* -------------------- read 40 bits -------------------- */
uint8_t DHT11_ReadData( DHT11_Data_TypeDef *data )
{
    uint8_t buf[ 5 ] = { 0u, 0u, 0u, 0u, 0u };
    uint8_t i, j;
    uint16_t timeout;
    uint8_t ret = DHT11_OK;

    /* Start signal: pull low 20ms. Keep this outside the critical section. */
    DHT11_DQ_OUT_LOW();
    DHT11_Delay_ms( 20u );

    /* Protect the ~4ms timing-critical response + 40-bit read window. */
    taskENTER_CRITICAL();

    DHT11_DQ_OUT_HIGH();
    DHT11_Delay_us( 30u );

    /* Wait for response low (~83us). */
    timeout = 0u;
    while ( DHT11_DQ_READ() != 0u ) {
        if ( ++timeout > 300u ) {
            ret = DHT11_ERR_NO_RESPONSE;
            goto dht_done;
        }
        DHT11_Delay_us( 1u );
    }

    /* Wait for response low to end. */
    timeout = 0u;
    while ( DHT11_DQ_READ() == 0u ) {
        if ( ++timeout > 300u ) {
            ret = DHT11_ERR_NO_RESPONSE;
            goto dht_done;
        }
        DHT11_Delay_us( 1u );
    }

    /* Wait for response high (~87us) to end; next is the first data bit. */
    timeout = 0u;
    while ( DHT11_DQ_READ() != 0u ) {
        if ( ++timeout > 300u ) {
            ret = DHT11_ERR_NO_RESPONSE;
            goto dht_done;
        }
        DHT11_Delay_us( 1u );
    }

    /* Read 40 bits, MSB first, sample at 40us into the high pulse. */
    for ( i = 0u; i < 5u; i++ ) {
        for ( j = 0u; j < 8u; j++ ) {
            timeout = 0u;
            while ( DHT11_DQ_READ() == 0u ) {
                if ( ++timeout > 300u ) {
                    ret = DHT11_ERR_NO_RESPONSE;
                    goto dht_done;
                }
                DHT11_Delay_us( 1u );
            }

            DHT11_Delay_us( 40u );
            buf[ i ] <<= 1;
            if ( DHT11_DQ_READ() != 0u ) {
                buf[ i ] |= 0x01u;
            }

            timeout = 0u;
            while ( DHT11_DQ_READ() != 0u ) {
                if ( ++timeout > 300u ) {
                    break;
                }
                DHT11_Delay_us( 1u );
            }
        }
    }

dht_done:
    taskEXIT_CRITICAL();

    data->raw[ 0 ] = buf[ 0 ];
    data->raw[ 1 ] = buf[ 1 ];
    data->raw[ 2 ] = buf[ 2 ];
    data->raw[ 3 ] = buf[ 3 ];
    data->raw[ 4 ] = buf[ 4 ];

    data->humidity_int = buf[ 0 ];
    data->humidity_dec = buf[ 1 ];
    data->temp_int     = buf[ 2 ];
    data->temp_sign    = ( uint8_t ) ( ( buf[ 3 ] & 0x80u ) >> 7 );
    data->temp_dec     = ( uint8_t ) ( buf[ 3 ] & 0x7Fu );

    if ( ret != DHT11_OK ) {
        return ret;
    }

    if ( ( buf[ 0 ] + buf[ 1 ] + buf[ 2 ] + buf[ 3 ] ) != buf[ 4 ] ) {
        return DHT11_ERR_CHECKSUM;
    }

    return DHT11_OK;
}
