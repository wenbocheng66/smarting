/**
 * 代码模板：STM32F103VET6 / 野火指南者 RGB 七色循环
 * 用法：复制本文件并重命名为 main.c，即可加入 Keil μVision5 工程。
 * 说明：中文注释按 GBK 编码保存，适配 μVision5 中文显示，避免乱码。
 *
 * 硬件连接（原理图第 2 页）：
 *   LED_R -> PB5   LED_G -> PB0   LED_B -> PB1
 *   RGB LED 共阳，低电平点亮，高电平熄灭
 */
#include "stm32f10x.h"

/* 若工程未添加 system_stm32f10x.c，这里用弱定义提供默认 8MHz HSI 时基 */
uint32_t SystemCoreClock __attribute__((weak)) = 8000000UL;
__weak void SystemInit(void) { }

#define LED_R_PIN   (1u << 5)
#define LED_G_PIN   (1u << 0)
#define LED_B_PIN   (1u << 1)
#define LED_MASK    (LED_R_PIN | LED_G_PIN | LED_B_PIN)

/* 七种颜色：数组中放“要点亮”的引脚（低电平） */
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
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;          /* 使能 GPIOB 时钟 */

    /* PB0 / PB1 / PB5：推挽输出，50MHz */
    GPIOB->CRL &= ~((0xFu << (0 * 4)) | (0xFu << (1 * 4)) | (0xFu << (5 * 4)));
    GPIOB->CRL |=  ((0x3u << (0 * 4)) | (0x3u << (1 * 4)) | (0x3u << (5 * 4)));

    GPIOB->ODR |= LED_MASK;                      /* 全高 = 全灭 */
}

static void RGB_SetColor(uint32_t on_pins)
{
    /* on_pins 中的引脚输出低（点亮），其余保持高（熄灭） */
    GPIOB->ODR = (GPIOB->ODR & ~LED_MASK) | (LED_MASK & ~on_pins);
}

int main(void)
{
    uint8_t i;

    RGB_Init();
    SysTick_Config(SystemCoreClock / 1000UL);    /* 1ms 节拍 */

    while (1) {
        for (i = 0; i < 7; i++) {
            RGB_SetColor(color_tab[i]);
            Delay_ms(500);                       /* 每种颜色保持 500ms */
        }
    }
}
