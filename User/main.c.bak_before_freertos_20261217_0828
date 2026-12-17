/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火指南者 STM32F103VET6：EXTI 中断按键控制 RGB 七色灯 + 蜂鸣器
  * @note    已直接接入 Keil 工程，核心实现见 exti_key_led_beep.c。
  *          按 KEY1(PA0)：开/关七色循环；按 KEY2(PC13)：蜂鸣器响 200ms。
  ******************************************************************************
  */
#include "stm32f10x.h"
#include "exti_key_led_beep.h"

int main(void)
{
    /* 初始化外部中断按键、RGB 七色灯、蜂鸣器与 1ms 时基 */
    ExtiKeyLedBeep_Init();

    /* 所有按键响应由 EXTI + SysTick 中断完成，主循环无需轮询 */
    while (1) {
    }
}
