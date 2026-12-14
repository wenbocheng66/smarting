#ifndef __USART_ECHO_H
#define __USART_ECHO_H

#include "stm32f10x.h"

/* 串口回响初始化：USART1, PA9(TX)/PA10(RX), 115200-8-N-1 */
void USART_Echo_Init(void);

#endif /* __USART_ECHO_H */
