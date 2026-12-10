/**
 * buzzer.c：蜂鸣器驱动（STM32F103VET6）
 * 说明：引脚用宏定义，请按开发板原理图修改 BUZZER_GPIO / BUZZER_PIN
 *       及有效电平 BUZZER_ACTIVE_LEVEL（低电平或高电平响）
 * 编码：GBK，适配 Keil uVision5 中文显示
 */
#include "stm32f10x.h"

/* ===== 按原理图修改此处 ===== */
#define BUZZER_RCC      RCC_APB2ENR_IOPBEN
#define BUZZER_GPIO     GPIOB
#define BUZZER_PIN      (1u << 8)      /* 默认 PB8，按实际连接调整 */
#define BUZZER_ACTIVE_LEVEL 0u         /* 0=低电平响，1=高电平响 */
/* =========================== */

#define BUZZER_ON()   (BUZZER_GPIO->BSRR = (BUZZER_ACTIVE_LEVEL ? (BUZZER_PIN)          : (BUZZER_PIN << 16)))
#define BUZZER_OFF()  (BUZZER_GPIO->BSRR = (BUZZER_ACTIVE_LEVEL ? (BUZZER_PIN << 16)    : (BUZZER_PIN)))

/* 初始化：推挽输出 50MHz，初始关闭 */
void Buzzer_Init(void)
{
    uint32_t pin = BUZZER_PIN;
    uint32_t shift;

    RCC->APB2ENR |= BUZZER_RCC;

    /* CRL 管低 8 位（Pin0-7），CRH 管高 8 位（Pin8-15） */
    if (pin & 0x00FFu) {
        shift = 0;
        while (!((pin >> shift) & 1u)) shift += 4;
    } else {
        shift = 0;
        while (!((pin >> (shift + 16)) & 1u)) shift += 4;
        shift += 16;
    }

    if (shift < 32) {
        uint32_t pos = (shift % 16) * 4;
        if (shift < 16) {
            BUZZER_GPIO->CRL &= ~(0xFu << pos);
            BUZZER_GPIO->CRL |=  (0x3u << pos);
        } else {
            BUZZER_GPIO->CRH &= ~(0xFu << pos);
            BUZZER_GPIO->CRH |=  (0x3u << pos);
        }
    }

    BUZZER_OFF();
}

void Buzzer_On(void)  { BUZZER_ON(); }
void Buzzer_Off(void) { BUZZER_OFF(); }
void Buzzer_Toggle(void)
{
    if (BUZZER_GPIO->ODR & BUZZER_PIN) {
        BUZZER_ON();
    } else {
        BUZZER_OFF();
    }
}
