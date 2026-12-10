/**
 * LED.C：RGB 七彩 LED 驱动（STM32F103VET6）
 * 硬件：LED_R -> PB5   LED_G -> PB0   LED_B -> PB1（共阳，低电平点亮）
 * 编码：GBK，适配 Keil uVision5 中文显示
 */
#include "stm32f10x.h"

#define LED_R_PIN   (1u << 5)
#define LED_G_PIN   (1u << 0)
#define LED_B_PIN   (1u << 1)
#define LED_MASK    (LED_R_PIN | LED_G_PIN | LED_B_PIN)

/* 初始化 PB0/PB1/PB5 为推挽输出 50MHz，初始全灭 */
void LED_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    GPIOB->CRL &= ~((0xFu << (0 * 4)) | (0xFu << (1 * 4)) | (0xFu << (5 * 4)));
    GPIOB->CRL |=  ((0x3u << (0 * 4)) | (0x3u << (1 * 4)) | (0x3u << (5 * 4)));
    GPIOB->ODR |= LED_MASK;
}

/* on_pins 中的引脚输出低（点亮），其余保持高（熄灭） */
void LED_SetColor(uint32_t on_pins)
{
    GPIOB->ODR = (GPIOB->ODR & ~LED_MASK) | (LED_MASK & ~on_pins);
}
