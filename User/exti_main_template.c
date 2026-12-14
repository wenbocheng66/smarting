/**
  ******************************************************************************
  * @file    exti_main_template.c
  * @brief   主函数模板：配合 exti_key_led_beep.c 使用（中断机制）
  * @note    这是模板文件，不会覆盖你现有的 main.c。
  *          使用方法：备份原 main.c 后，把本文件内容复制进 main.c，
  *          再把 exti_key_led_beep.c 加入 Keil 工程的 USER 组。
  *          编码：GBK。
  ******************************************************************************
  */
#include "stm32f10x.h"
#include "exti_key_led_beep.h"

int main(void)
{
    /* 初始化外部中断按键、RGB 七色灯、蜂鸣器与 1ms 时基 */
    ExtiKeyLedBeep_Init();

    /* 所有动作由中断完成，主循环无任务 */
    while (1) {
        /* 可在这里添加其它任务；按键响应不会被阻塞 */
    }
}
