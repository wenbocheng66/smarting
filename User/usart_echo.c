/**
  ******************************************************************************
  * @file    usart_echo.c
  * @brief   USART1 串口模块：接收一串数字，只回显最后一个数字
  * @note    引脚：PA9=USART1_TX，PA10=USART1_RX
  *          参数：115200, 8 数据位, 1 停止位, 无校验, 无流控
  *          方式：接收中断记下最后一个字节，空闲 50ms 后回显
  ******************************************************************************
  */
#include "usart_echo.h"

/* 一串数字结束后允许的空闲时间（单位 ms），可按需要调大/调小 */
#define ECHO_IDLE_MS   50

/* 中断间共享的状态，加 volatile 防止编译器优化 */
static volatile uint8_t  s_last_byte = 0;   /* 本串收到的最后一个字节 */
static volatile uint16_t s_idle_ms   = 0;   /* 距上一个字节的空闲时间 */
static volatile uint8_t  s_pending   = 0;   /* 是否有一串数据待回显 */

/**
 * @brief  SysTick 中断服务函数：1ms 时基，判断一串数字是否结束
 */
void SysTick_Handler(void)
{
    if (s_pending)
    {
        if (++s_idle_ms >= ECHO_IDLE_MS)
        {
            /* 空闲超时，认为一串数字已结束，只回发最后收到的那一个 */
            USART_SendData(USART1, s_last_byte);
            while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);

            s_pending = 0;
            s_idle_ms = 0;
        }
    }
}

/**
 * @brief  USART1 中断服务函数：只记录最后一个字节，不立即回发
 */
void USART1_IRQHandler(void)
{
    if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
    {
        /* 读数据寄存器会清除 RXNE 标志 */
        s_last_byte = (uint8_t)USART_ReceiveData(USART1);
        s_pending   = 1;      /* 标记收到新串 */
        s_idle_ms   = 0;      /* 重新开始计时 */
    }
}

/**
 * @brief  初始化 USART1 回显与 1ms 系统节拍
 */
void USART_Echo_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 使能时钟：GPIOA、USART1、AFIO 均挂在 APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9  -> USART1_TX：复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10 -> USART1_RX：浮空输入 */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* USART1 参数配置 */
    USART_InitStructure.USART_BaudRate            = 115200;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);

    /* 抢占优先级 1，子优先级 1 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    NVIC_InitStructure.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* 开启接收中断并使能 USART1 */
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);

    /* 配置 SysTick 1ms 中断，用于空闲超时判断 */
    SysTick_Config(SystemCoreClock / 1000);
}
