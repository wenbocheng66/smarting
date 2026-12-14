/**
  ******************************************************************************
  * @file    echo_main.c
  * @brief   串口回响工程主函数（配套 USART_Echo.uvprojx）
  * @note    系统时钟由 system_stm32f10x.c 初始化为 72MHz
  *          串口初始化与回响逻辑见 usart_echo.c
  ******************************************************************************
  */
#include "stm32f10x.h"
#include "usart_echo.h"

int main(void)
{
    /* 初始化 USART1 回响：115200-8-N-1，PA9/PA10 */
    USART_Echo_Init();

    /* 回响完全在 USART1 接收中断中完成，主循环留空 */
    while (1) {
    }
}
