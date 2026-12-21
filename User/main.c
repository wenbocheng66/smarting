/**
  ******************************************************************************
  * @file    main.c
  * @brief   STM32F103ZE + FreeRTOS + DHT11 + ILI9341 display
  * @note    KEY1(PA0): switch LCD page and toggle LED color cycle
  *          KEY2(PC13): buzzer for 200ms
  *          LCD page0: white bg / black text (uptime + readings)
  *          LCD page1: blue bg / white text (temperature + humidity)
  *          USART1(115200) still prints readings every 2.5s.
  ******************************************************************************
  */
#include "stm32f10x.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "exti_key_led_beep.h"
#include "usart1_print.h"
#include "dht11.h"
#include "display.h"
#include "xpt2046.h"
#include "mpu6050.h"

/* Tap anywhere on the touch panel -> run the K1 action (switch LCD page and
 * toggle the RGB colour cycle). Presence is detected from raw ADC values (not
 * the PENIRQ line alone), so a missing/misconfigured PENIRQ does not disable
 * touch. No coordinate calibration is needed for a whole-screen tap. */
static void Touch_Task( void *pvParameters )
{
    uint16_t adx, ady;
    uint8_t pen, pressed, was_pressed = 0u;

    ( void ) pvParameters;

    for ( ;; ) {
        XPT2046_DebugRaw( &adx, &ady, &pen );

        /* A press is either PENIRQ asserted or both ADCs in the valid window. */
        pressed = ( pen || ( ( adx >= XPT_AD_MIN ) && ( adx <= XPT_AD_MAX ) &&
                             ( ady >= XPT_AD_MIN ) && ( ady <= XPT_AD_MAX ) ) )
                  ? 1u : 0u;

        if ( pressed && !was_pressed ) {
            /* debounce: wait and re-check */
            vTaskDelay( pdMS_TO_TICKS( 40 ) );
            XPT2046_DebugRaw( &adx, &ady, &pen );
            pressed = ( pen || ( ( adx >= XPT_AD_MIN ) && ( adx <= XPT_AD_MAX ) &&
                                 ( ady >= XPT_AD_MIN ) && ( ady <= XPT_AD_MAX ) ) )
                      ? 1u : 0u;
            if ( pressed ) {
                printf( "TAP raw=%u,%u pen=%u -> K1\r\n",
                        ( unsigned ) adx, ( unsigned ) ady, ( unsigned ) pen );
                ExtiKeyLedBeep_TriggerK1();

                /* wait for release to avoid auto-repeat */
                do {
                    XPT2046_DebugRaw( &adx, &ady, &pen );
                    pressed = ( pen || ( ( adx >= XPT_AD_MIN ) && ( adx <= XPT_AD_MAX ) &&
                                         ( ady >= XPT_AD_MIN ) && ( ady <= XPT_AD_MAX ) ) )
                              ? 1u : 0u;
                    vTaskDelay( pdMS_TO_TICKS( 30 ) );
                } while ( pressed );
                vTaskDelay( pdMS_TO_TICKS( 80 ) );
            }
            was_pressed = 0u;
        } else if ( !pressed ) {
            was_pressed = 0u;
        }
        vTaskDelay( pdMS_TO_TICKS( 20 ) );
    }
}

/* Poll the MPU6050 shake-to-step detector. Every accepted shake increments
 * the step count once; the value is pushed to the display module and printed
 * on USART1 for debug/calibration. */
static void MPU6050_Task( void *pvParameters )
{
    uint8_t id;

    ( void ) pvParameters;

    id = MPU6050_ReadID();
    if ( id == 0x68u ) {
        USART1_PrintStr( "MPU6050 detected (WHO_AM_I=0x68)\r\n" );
    } else {
        printf( "MPU6050 WHO_AM_I=0x%02X (check PB6/PB7 wiring)\r\n", ( unsigned ) id );
    }

    for ( ;; ) {
        if ( MPU6050_StepUpdate() ) {
            printf( "STEP %lu\r\n", ( unsigned long ) MPU6050_GetSteps() );
        }
        Display_SetSteps( MPU6050_GetSteps() );
        vTaskDelay( pdMS_TO_TICKS( 20 ) );   /* 50 Hz sampling */
    }
}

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
            Display_SetReading( &dht );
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

    /* LCD init drives PD12 low to turn on the backlight. */
    Display_Init();
    XPT2046_Init();
    ExtiKeyLedBeep_Init();
    DHT11_Init();
    MPU6050_Init();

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

    xTaskCreate( Display_Task,
                 "Display",
                 256,
                 NULL,
                 1,
                 NULL );

    xTaskCreate( Touch_Task,
                 "Touch",
                 256,
                 NULL,
                 1,
                 NULL );

    xTaskCreate( MPU6050_Task,
                 "MPU6050",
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
