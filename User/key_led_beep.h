#ifndef __KEY_LED_BEEP_H
#define __KEY_LED_BEEP_H

/*
 * 模块：按键控制 RGB 七色灯 + 蜂鸣器（野火指南者 STM32F103VET6）
 * 依据原理图：野火_指南者原理图_2020-05-06.pdf
 *
 * 硬件连接：
 *   KEY1 -> PA0   （按下=高电平，外部4.7K下拉，浮空输入）
 *   KEY2 -> PC13  （按下=高电平，外部4.7K下拉，浮空输入）
 *   LED_R -> PB5  LED_G -> PB0  LED_B -> PB1 （共阳极，低电平点亮）
 *   BEEP  -> PA8  （高电平响，NPN三极管驱动）
 *
 * 用法（在原 main.c 中）：
 *   1) 包含本头文件：#include "key_led_beep.h"
 *   2) main() 初始化后调用一次：KeyLedBeep_Init();
 *   3) while(1) 中循环调用：KeyLedBeep_Process();
 *   注意：本模块使用软件延时，不占用 SysTick，不会与 main.c 的 SysTick_Handler 冲突。
 */

void KeyLedBeep_Init(void);      /* 初始化按键/RGB/蜂鸣器 GPIO */
void KeyLedBeep_Process(void);   /* 主循环中调用：按键扫描 + 七色循环 */

#endif /* __KEY_LED_BEEP_H */
