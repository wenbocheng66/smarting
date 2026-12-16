/**
  ******************************************************************************
  * @file    usart1_print.c
  * @brief   USART1 初始化 + printf 重定向（fputc）
  * @note    引脚（依据野火指南者原理图）：USART1 TX=PA9 / RX=PA10, 115200-8-N-1
  *          PA9/PA10 经 CH340G 转 USB，连接电脑后在野火多功能调试助手打开对应
  *          串口（波特率 115200）即可看到打印的信息。
  *          采用轮询发送，不占用中断，避免与其它模块的 SysTick_Handler 冲突。
  ******************************************************************************
  */
#include "usart1_print.h"
#include <stdio.h>

/**
 * @brief  初始化 USART1: 115200-8-N-1, PA9(TX)/PA10(RX)
 */
void USART1_Print_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    /* 使能时钟：GPIOA、USART1、AFIO 均在 APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA  |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 = USART1_TX：复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10 = USART1_RX：浮空输入 */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate            = 115200;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);

    USART_Cmd(USART1, ENABLE);
}

/**
 * @brief  发送单个字符（轮询等待发送完成）
 */
int USART1_PutChar(int ch)
{
    /* 等待发送数据寄存器为空 */
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
    }
    USART_SendData(USART1, (uint16_t)ch);
    return ch;
}

/**
 * @brief  发送以 '\0' 结尾的字符串
 */
void USART1_PrintStr(const char *str)
{
    while (*str != '\0') {
        USART1_PutChar(*str++);
    }
}

/**
 * @brief  printf 底层重定向：把 stdout 输出到 USART1
 * @note   使用 MicroLIB（工程已勾选 Use MicroLIB），仅需实现 fputc
 */
int fputc(int ch, FILE *f)
{
    (void)f;
    return USART1_PutChar(ch);
}
