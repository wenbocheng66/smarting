/**
  ******************************************************************************
  * @file    exti_key_led_beep.c
  * @brief   EXTI keys + RGB cycle + buzzer, adapted to FreeRTOS.
  * @note    The SysTick_Handler and SysTick_Config() of the bare-metal version
  *          were removed: SysTick now belongs to the FreeRTOS kernel.
  *          Timing/debounce is done in ExtiKeyLedBeep_Task() using
  *          xTaskGetTickCount() with a 1ms period.
  *
  *          Hardware (Fire Guide STM32F103VET6 / ZE):
  *            KEY1 = PA0, KEY2 = PC13 (active high)
  *            RGB  = PB5(R) / PB0(G) / PB1(B), common anode, low = on
  *            BEEP = PA8, high = on
  ******************************************************************************
  */
#include "exti_key_led_beep.h"
#include "FreeRTOS.h"
#include "task.h"
#include "misc.h"
#include "display.h"

/* -------------------- hardware definitions -------------------- */
#define KEY1_GPIO_PORT      GPIOA
#define KEY1_GPIO_CLK       RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PIN       GPIO_Pin_0
#define KEY1_EXTI_LINE      EXTI_Line0
#define KEY1_EXTI_IRQn      EXTI0_IRQn
#define KEY1_PORT_SOURCE    GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE     GPIO_PinSource0

#define KEY2_GPIO_PORT      GPIOC
#define KEY2_GPIO_CLK       RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PIN       GPIO_Pin_13
#define KEY2_EXTI_LINE      EXTI_Line13
#define KEY2_EXTI_IRQn      EXTI15_10_IRQn
#define KEY2_PORT_SOURCE    GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE     GPIO_PinSource13

#define RGB_GPIO_PORT       GPIOB
#define RGB_GPIO_CLK        RCC_APB2Periph_GPIOB
#define RGB_R_PIN           GPIO_Pin_5
#define RGB_G_PIN           GPIO_Pin_0
#define RGB_B_PIN           GPIO_Pin_1
/* Full RGB: PB5(R)/PB0(G)/PB1(B). LCD backlight is PD12, not PB1. */
#define RGB_MASK            ( RGB_R_PIN | RGB_G_PIN | RGB_B_PIN )

#define BEEP_GPIO_PORT      GPIOA
#define BEEP_GPIO_CLK       RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN       GPIO_Pin_8

/* -------------------- timing parameters -------------------- */
#define COLOR_HOLD_MS       500u
#define BEEP_ON_MS          200u
#define KEY_DEBOUNCE_MS     50u
#define KEY_RELEASE_MAX_MS  1000u

/* Common-anode RGB: low level lights a channel. */
#define COLOR_RED           RGB_R_PIN
#define COLOR_GREEN         RGB_G_PIN
#define COLOR_BLUE          RGB_B_PIN
#define COLOR_YELLOW        ( RGB_R_PIN | RGB_G_PIN )
#define COLOR_CYAN          ( RGB_G_PIN | RGB_B_PIN )
#define COLOR_MAGENTA       ( RGB_R_PIN | RGB_B_PIN )
#define COLOR_WHITE         RGB_MASK

static const uint16_t color_table[ 7 ] = {
    COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW,
    COLOR_CYAN, COLOR_MAGENTA, COLOR_WHITE
};

/* -------------------- shared state -------------------- */
static volatile uint32_t g_beep_off_ms;
static volatile uint32_t g_next_color_ms;
static volatile uint8_t  g_color_running;
static volatile uint8_t  g_color_index;

/* key state: 0=idle, 1=debouncing, 2=waiting for release */
static volatile uint8_t  g_key1_state;
static volatile uint8_t  g_key2_state;
static volatile uint16_t g_key1_cnt;
static volatile uint16_t g_key2_cnt;
/* Set by touch (tap anywhere) to run the K1 action inside this task. */
static volatile uint8_t  g_trigger_k1;

/* -------------------- internal helpers -------------------- */
static void RGB_SetColor( uint16_t on_pins )
{
    RGB_GPIO_PORT->ODR = ( uint16_t ) ( ( RGB_GPIO_PORT->ODR & ~RGB_MASK )
                                      | ( RGB_MASK & ( uint16_t ) ~on_pins ) );
}

static void RGB_TurnOff( void )
{
    RGB_GPIO_PORT->ODR |= RGB_MASK;
}

static void EXTI_Reenable( uint32_t line )
{
    EXTI_ClearITPendingBit( line );
    EXTI->IMR |= line;
}

static void ColorCycle_Start( uint32_t now )
{
    g_color_running = 1u;
    g_color_index = 0u;
    RGB_SetColor( color_table[ g_color_index ] );
    g_color_index = 1u;
    g_next_color_ms = now + COLOR_HOLD_MS;
}

static void ColorCycle_Stop( void )
{
    g_color_running = 0u;
    RGB_TurnOff();
}

static void KEY1_Action( uint32_t now )
{
    if ( g_color_running ) {
        ColorCycle_Stop();
    } else {
        ColorCycle_Start( now );
    }

    /* K1 also switches the LCD page while keeping the original LED function. */
    Display_NextPage();
}

static void KEY2_Action( uint32_t now )
{
    BEEP_GPIO_PORT->BSRR = BEEP_GPIO_PIN;
    g_beep_off_ms = now + BEEP_ON_MS;
}

static void KEY_StateMachine( volatile uint8_t *state, volatile uint16_t *cnt,
                              GPIO_TypeDef *port, uint16_t pin,
                              uint32_t line, uint32_t now,
                              void ( *action ) ( uint32_t ) )
{
    if ( *state == 1u ) {
        if ( ( port->IDR & pin ) == 0u ) {
            *state = 0u;
            EXTI_Reenable( line );
            return;
        }
        if ( ++( *cnt ) >= KEY_DEBOUNCE_MS ) {
            action( now );
            *state = 2u;
            *cnt = 0u;
        }
    } else if ( *state == 2u ) {
        if ( ( port->IDR & pin ) == 0u || ++( *cnt ) >= KEY_RELEASE_MAX_MS ) {
            *state = 0u;
            *cnt = 0u;
            EXTI_Reenable( line );
        }
    }
}

/* -------------------- interrupt handlers -------------------- */
void EXTI0_IRQHandler( void )
{
    if ( EXTI_GetITStatus( KEY1_EXTI_LINE ) != RESET ) {
        EXTI_ClearITPendingBit( KEY1_EXTI_LINE );
        if ( g_key1_state == 0u ) {
            g_key1_state = 1u;
            g_key1_cnt = 0u;
            EXTI->IMR &= ~KEY1_EXTI_LINE;
        }
    }
}

void EXTI15_10_IRQHandler( void )
{
    if ( EXTI_GetITStatus( KEY2_EXTI_LINE ) != RESET ) {
        EXTI_ClearITPendingBit( KEY2_EXTI_LINE );
        if ( g_key2_state == 0u ) {
            g_key2_state = 1u;
            g_key2_cnt = 0u;
            EXTI->IMR &= ~KEY2_EXTI_LINE;
        }
    }
}

/* -------------------- FreeRTOS task -------------------- */
void ExtiKeyLedBeep_Task( void *pvParameters )
{
    ( void ) pvParameters;

    for ( ;; ) {
        uint32_t now = xTaskGetTickCount();

        if ( g_beep_off_ms != 0u &&
             ( int32_t ) ( now - g_beep_off_ms ) >= 0 ) {
            BEEP_GPIO_PORT->BRR = BEEP_GPIO_PIN;
            g_beep_off_ms = 0u;
        }

        if ( g_color_running &&
             ( int32_t ) ( now - g_next_color_ms ) >= 0 ) {
            g_next_color_ms = now + COLOR_HOLD_MS;
            RGB_SetColor( color_table[ g_color_index ] );
            g_color_index = ( uint8_t ) ( ( g_color_index + 1u ) % 7u );
        }

        KEY_StateMachine( &g_key1_state, &g_key1_cnt,
                          KEY1_GPIO_PORT, KEY1_GPIO_PIN,
                          KEY1_EXTI_LINE, now, KEY1_Action );
        KEY_StateMachine( &g_key2_state, &g_key2_cnt,
                          KEY2_GPIO_PORT, KEY2_GPIO_PIN,
                          KEY2_EXTI_LINE, now, KEY2_Action );

        /* Touch tap anywhere -> run exactly the K1 action in this task
         * context (avoids cross-task access to the LED/page state). */
        if ( g_trigger_k1 != 0u ) {
            g_trigger_k1 = 0u;
            KEY1_Action( now );
        }

        vTaskDelay( 1 ); /* configTICK_RATE_HZ = 1000 -> 1ms */
    }
}

/* -------------------- public API -------------------- */
void ExtiKeyLedBeep_Init( void )
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd( RCC_APB2Periph_AFIO | KEY1_GPIO_CLK |
                            KEY2_GPIO_CLK | RGB_GPIO_CLK | BEEP_GPIO_CLK, ENABLE );

    GPIO_InitStructure.GPIO_Pin  = KEY1_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init( KEY1_GPIO_PORT, &GPIO_InitStructure );

    GPIO_InitStructure.GPIO_Pin = KEY2_GPIO_PIN;
    GPIO_Init( KEY2_GPIO_PORT, &GPIO_InitStructure );

    GPIO_InitStructure.GPIO_Pin   = RGB_MASK;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( RGB_GPIO_PORT, &GPIO_InitStructure );
    RGB_TurnOff();

    GPIO_InitStructure.GPIO_Pin = BEEP_GPIO_PIN;
    GPIO_Init( BEEP_GPIO_PORT, &GPIO_InitStructure );
    BEEP_GPIO_PORT->BRR = BEEP_GPIO_PIN;

    GPIO_EXTILineConfig( KEY1_PORT_SOURCE, KEY1_PIN_SOURCE );
    EXTI_InitStructure.EXTI_Line    = KEY1_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init( &EXTI_InitStructure );

    GPIO_EXTILineConfig( KEY2_PORT_SOURCE, KEY2_PIN_SOURCE );
    EXTI_InitStructure.EXTI_Line    = KEY2_EXTI_LINE;
    EXTI_Init( &EXTI_InitStructure );

    /*
     * NVIC priority group 4 is set in main() before scheduler start.
     * Priority 5 equals configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY,
     * so these ISRs are compatible with FreeRTOS critical sections.
     */
    NVIC_InitStructure.NVIC_IRQChannel                   = KEY1_EXTI_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority =
        configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init( &NVIC_InitStructure );

    NVIC_InitStructure.NVIC_IRQChannel = KEY2_EXTI_IRQn;
    NVIC_Init( &NVIC_InitStructure );

    g_beep_off_ms   = 0u;
    g_next_color_ms = 0u;
    g_color_running = 0u;
    g_color_index   = 0u;
    g_key1_state    = 0u;
    g_key2_state    = 0u;
    g_key1_cnt      = 0u;
    g_key2_cnt      = 0u;
    g_trigger_k1    = 0u;
}

void ExtiKeyLedBeep_TriggerK1( void )
{
    g_trigger_k1 = 1u;
}
