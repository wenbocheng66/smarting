#ifndef __EXTI_KEY_LED_BEEP_H
#define __EXTI_KEY_LED_BEEP_H

/*
 * 模块：外部中断按键控制 RGB 七色灯 + 蜂鸣器（野火指南者 STM32F103VET6）
 * 依据原理图：野火_指南者原理图_2020-05-06.pdf
 *
 * 硬件连接：
 *   KEY1 -> PA0   （按下=高电平，外部4.7K下拉，浮空输入，EXTI0）
 *   KEY2 -> PC13  （按下=高电平，外部4.7K下拉，浮空输入，EXTI13）
 *   LED_R -> PB5  LED_G -> PB0  LED_B -> PB1 （共阳极，低电平点亮）
 *   BEEP  -> PA8  （高电平响，三极管驱动）
 *
 * 使用方法：
 *   1) 将 exti_key_led_beep.c 加入 Keil 工程 USER 组；
 *   2) 删除 stm32f10x_it.c 中空的 SysTick_Handler（避免重复定义）；
 *   3) main() 中调用一次 ExtiKeyLedBeep_Init()，随后 while(1) 留空即可。
 *
 * 注意：本模块占用 SysTick 作为 1ms 时基，并接管 EXTI0 / EXTI15_10 中断。
 */

void ExtiKeyLedBeep_Init(void);      /* 初始化外部中断、RGB、蜂鸣器与 SysTick */
void ExtiKeyLedBeep_Process(void);   /* 预留接口：当前无需在主循环中调用 */

#endif /* __EXTI_KEY_LED_BEEP_H */
