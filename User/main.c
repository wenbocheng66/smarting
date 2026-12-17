/**
  ******************************************************************************
  * @file    main.c
  * @brief   STM32F103ZE + FreeRTOS V11.1.0 + DHT11 room temperature monitor
  * @note    KEY1(PA0): toggle 7-color RGB cycle
  *          KEY2(PC13): buzzer for 200ms
  *          USART1(115200) prints room temperature/humidity every 2.5s.
  ******************************************************************************
  */
#include "stm32f10x.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "exti_key_led_beep.h"
#include "usart1_print.h"
#include "dht11.h"

static void DHT11_Task( void *pvParameters )
{
    DHT11_Data_TypeDef dht;
    uint8_t ret;

    ( void ) pvParameters;

    /* DHT11 needs >=2s after power-up before the first readout. */
    vTaskDelay( pdMS_TO_TICKS( 2000 ) );
    USART1_PrintStr( "FreeRTOS + DHT11 temperature monitor started\r\n" );

    for ( ;; ) {
        ret = DHT11_ReadData( &dht );

        if ( ret == DHT11_OK ) {
            printf( "Room temp : %s%d.%d C\r\n",
                    ( dht.temp_sign != 0u ) ? "-" : "",
                    dht.temp_int, dht.temp_dec );
            printf( "Humidity  : %d.%d %%RH\r\n",
                    dht.humidity_int, dht.humidity_dec );
        } else if ( ret == DHT11_ERR_NO_RESPONSE ) {
            USART1_PrintStr( "DHT11: no response, check PE6 wiring\r\n" );
        } else {
            USART1_PrintStr( "DHT11: checksum error\r\n" );
        }

        /* DHT11 minimum interval between two reads is about 2s. */
        vTaskDelay( pdMS_TO_TICKS( 2500 ) );
    }
}

int main( void )
{
    /* Cortex-M3: use all 4 priority bits as preemption priority. */
    NVIC_PriorityGroupConfig( NVIC_PriorityGroup_4 );

    USART1_Print_Init();
    ExtiKeyLedBeep_Init();
    DHT11_Init();

    xTaskCreate( ExtiKeyLedBeep_Task,
                 "Keys",
                 128,
                 NULL,
                 2,
                 NULL );

    xTaskCreate( DHT11_Task,
                 "DHT11",
                 256,
                 NULL,
                 1,
                 NULL );

    USART1_PrintStr( "Starting FreeRTOS scheduler...\r\n" );
    vTaskStartScheduler();

    /* Should never reach here unless heap is exhausted. */
    for ( ;; ) {
    }
}
