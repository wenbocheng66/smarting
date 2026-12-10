/**
 * ??“???” STM32F103VET6 —— RGB ????
 * ????(????? 2 ?):
 *   LED_R -> PB5   LED_G -> PB0   LED_B -> PB1
 *   RGB LED ??,?????,?????
 * Keil uVision5:?? STM32F103VE ??,??????????
 */
#include "stm32f10x.h"
#include "key_led_beep.h"   /* KEY1/KEY2/RGB LED/Beeper module */

/* ?????? system_stm32f10x.c,?????????? 8MHz HSI ?? */
uint32_t SystemCoreClock __attribute__((weak)) = 8000000UL;
__weak void SystemInit(void) { }

#define LED_R_PIN   (1u << 5)
#define LED_G_PIN   (1u << 0)
#define LED_B_PIN   (1u << 1)
#define LED_MASK    (LED_R_PIN | LED_G_PIN | LED_B_PIN)

/* ????:????“???”???(???) */
#define C_RED       (LED_R_PIN)
#define C_GREEN     (LED_G_PIN)
#define C_BLUE      (LED_B_PIN)
#define C_YELLOW    (LED_R_PIN | LED_G_PIN)
#define C_CYAN      (LED_G_PIN  | LED_B_PIN)
#define C_MAGENTA   (LED_R_PIN | LED_B_PIN)
#define C_WHITE     (LED_R_PIN | LED_G_PIN | LED_B_PIN)

static const uint32_t color_tab[7] = {
    C_RED, C_GREEN, C_BLUE, C_YELLOW, C_CYAN, C_MAGENTA, C_WHITE
};

static volatile uint32_t ms_counter;

void SysTick_Handler(void)
{
    if (ms_counter) {
        ms_counter--;
    }
}

static void Delay_ms(uint32_t ms)
{
    ms_counter = ms;
    while (ms_counter);
}

static void RGB_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;          /* ?? GPIOB ?? */

    /* PB0 / PB1 / PB5:????,50MHz */
    GPIOB->CRL &= ~((0xFu << (0 * 4)) | (0xFu << (1 * 4)) | (0xFu << (5 * 4)));
    GPIOB->CRL |=  ((0x3u << (0 * 4)) | (0x3u << (1 * 4)) | (0x3u << (5 * 4)));

    GPIOB->ODR |= LED_MASK;                      /* ?? = ?? */
}

static void RGB_SetColor(uint32_t on_pins)
{
    /* on_pins ???????(??),?????(??) */
    GPIOB->ODR = (GPIOB->ODR & ~LED_MASK) | (LED_MASK & ~on_pins);
}

int main(void)
{
    uint8_t i;

    RGB_Init();
    SysTick_Config(SystemCoreClock / 1000UL);    /* 1ms ?? */
    KeyLedBeep_Init();          /* init keys, RGB LED and beeper */

    while (1) {
        KeyLedBeep_Process();    /* handle KEY1/KEY2 and color cycle */
    }
}

