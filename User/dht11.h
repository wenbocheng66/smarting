#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/*
 * DHT11 temperature/humidity sensor (one wire).
 * Fire Guide board: data pin = PE6, with 2.7K pull-up.
 * Timing uses the Cortex-M3 DWT cycle counter, so SysTick remains
 * owned by FreeRTOS. The 40-bit read runs inside a critical section.
 */

#define DHT11_GPIO_PORT      GPIOE
#define DHT11_GPIO_CLK       RCC_APB2Periph_GPIOE
#define DHT11_GPIO_PIN       GPIO_Pin_6          /* PE6 */

#define DHT11_DQ_OUT_HIGH()  ( DHT11_GPIO_PORT->BSRR = DHT11_GPIO_PIN )
#define DHT11_DQ_OUT_LOW()   ( DHT11_GPIO_PORT->BRR  = DHT11_GPIO_PIN )
#define DHT11_DQ_READ()      ( ( DHT11_GPIO_PORT->IDR & DHT11_GPIO_PIN ) ? 1 : 0 )

#define DHT11_OK              0u
#define DHT11_ERR_NO_RESPONSE 1u
#define DHT11_ERR_CHECKSUM    2u

typedef struct {
    uint8_t humidity_int;
    uint8_t humidity_dec;
    uint8_t temp_int;
    uint8_t temp_dec;
    uint8_t temp_sign;      /* 0 = positive, 1 = negative */
    uint8_t raw[ 5 ];
} DHT11_Data_TypeDef;

void    DHT11_Init( void );
uint8_t DHT11_ReadData( DHT11_Data_TypeDef *data );
void    DHT11_Delay_ms( uint16_t ms );

#endif /* __DHT11_H */
