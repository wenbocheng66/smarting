/**
  ******************************************************************************
  * @file    usart1_print.h
  * @brief   USART1 串口打印（printf 重定向），供野火多功能调试助手显示
  * @note    USART1: PA9(TX)/PA10(RX), 115200-8-N-1
  ******************************************************************************
  */
#ifndef __USART1_PRINT_H
#define __USART1_PRINT_H

#include "stm32f10x.h"

/* 初始化 USART1（115200-8-N-1），之后可直接使用 printf */
void USART1_Print_Init(void);

/* 发送单个字符（printf 底层调用） */
int  USART1_PutChar(int ch);

/* 发送字符串 */
void USART1_PrintStr(const char *str);

#endif /* __USART1_PRINT_H */
