/**
  ******************************************************************************
  * @file    usart_echo.c
  * @brief   USART1 串口控制：输入数字控制 RGB 灯与蜂鸣器
  * @note    引脚（依据野火指南者原理图）：
  *            USART1 : PA9(TX) / PA10(RX), 115200-8-N-1
  *            RGB    : PB5(R) / PB0(G) / PB1(B)，共阳极，低电平亮、高电平灭
  *            BEEP   : PA8，高电平响、低电平不响
  *          控制命令（串口助手字符发送）：
  *            0 -> 灯和蜂鸣器全灭
  *            1 -> 灯亮（RGB 全亮白光）
  *            2 -> 灯灭
  *            3 -> 蜂鸣器响
  *            4 -> 蜂鸣器不响
  *          实现：USART 接收中断记下最后一个字符，SysTick 提供 1ms 时基，
  *                空闲 50ms 后由 SysTick 中断执行动作并回显该数字。
  ******************************************************************************
  */
#include "usart_echo.h"

/* ==================== 硬件引脚定义 ==================== */
#define RGB_GPIO_PORT       GPIOB
#define RGB_GPIO_CLK        RCC_APB2Periph_GPIOB
#define RGB_R_PIN           GPIO_Pin_5          /* PB5 */
#define RGB_G_PIN           GPIO_Pin_0          /* PB0 */
#define RGB_B_PIN           GPIO_Pin_1          /* PB1 */
#define RGB_MASK            (RGB_R_PIN | RGB_G_PIN | RGB_B_PIN)

#define BEEP_GPIO_PORT      GPIOA
#define BEEP_GPIO_PIN       GPIO_Pin_8          /* PA8 */

/* 一串数字结束后允许的空闲时间（单位 ms），由 SysTick 1ms 时基累加 */
#define ECHO_IDLE_MS        50u

/* 中断间共享的状态，加 volatile 防止编译器优化 */
static volatile uint8_t  s_last_byte = 0;   /* 本串收到的最后一个字节 */
static volatile uint16_t s_idle_ms   = 0;   /* 距上一个字节的空闲时间（SysTick 累加） */
static volatile uint8_t  s_pending   = 0;   /* 是否有一串数据待处理 */

/* ==================== 动作函数 ==================== */
/* 共阳极：GPIO_ResetBits = 低电平 = 亮；GPIO_SetBits = 高电平 = 灭 */
static void Action_AllOff(void)
{
    GPIO_SetBits(RGB_GPIO_PORT, RGB_MASK);          /* 灯全灭 */
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);  /* 蜂鸣器不响 */
}

static void Action_LedOn(void)
{
    GPIO_ResetBits(RGB_GPIO_PORT, RGB_MASK);        /* RGB 全亮（白光） */
}

static void Action_LedOff(void)
{
    GPIO_SetBits(RGB_GPIO_PORT, RGB_MASK);          /* 灯全灭 */
}

static void Action_BeepOn(void)
{
    GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);    /* 蜂鸣器响 */
}

static void Action_BeepOff(void)
{
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);  /* 蜂鸣器不响 */
}

/* 根据收到的数字执行命令，兼容 ASCII('0'~'4') 与裸数值(0~4) */
static void Command_Execute(uint8_t cmd)
{
    if (cmd >= '0' && cmd <= '4') {
        cmd = (uint8_t)(cmd - '0');                /* ASCII 转数字 */
    }

    switch (cmd) {
        case 0: Action_AllOff();   break;          /* 全灭 */
        case 1: Action_LedOn();    break;          /* 灯亮 */
        case 2: Action_LedOff();   break;          /* 灯灭 */
        case 3: Action_BeepOn();   break;          /* 蜂鸣器响 */
        case 4: Action_BeepOff();  break;          /* 蜂鸣器不响 */
        default: break;                            /* 其它字符忽略 */
    }
}

/* ==================== 中断服务函数 ==================== */

/**
 * @brief  SysTick 中断服务函数：1ms 时基，空闲超时后执行命令
 */
void SysTick_Handler(void)
{
    if (s_pending)
    {
        if (++s_idle_ms >= ECHO_IDLE_MS)
        {
            /* 空闲超时，认为一串数字已结束，执行最后一个数字对应的动作 */
            Command_Execute(s_last_byte);

            /* 回显该数字，便于在串口助手确认收到 */
            USART_SendData(USART1, s_last_byte);
            while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);

            s_pending = 0;
            s_idle_ms = 0;
        }
    }
}

/**
 * @brief  USART1 中断服务函数：只记录最后一个字节，不立即处理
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
 * @brief  初始化 USART1、SysTick 以及 RGB/蜂鸣器 GPIO
 */
void USART_Echo_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 使能时钟：GPIOA(GPIO/USART1/蜂鸣器PA8)、GPIOB(RGB)、AFIO 均在 APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_GPIOB  |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* USART1 TX = PA9：复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* USART1 RX = PA10：浮空输入 */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* RGB(PB0/PB1/PB5)：推挽输出，上电全灭（高电平） */
    GPIO_InitStructure.GPIO_Pin   = RGB_MASK;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_GPIO_PORT, &GPIO_InitStructure);
    GPIO_SetBits(RGB_GPIO_PORT, RGB_MASK);

    /* BEEP(PA8)：推挽输出，上电不响（低电平） */
    GPIO_InitStructure.GPIO_Pin = BEEP_GPIO_PIN;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);

    /* USART1 参数配置：115200-8-N-1 */
    USART_InitStructure.USART_BaudRate            = 115200;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);

    /* NVIC：USART1 抢占优先级 1，子优先级 1 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    NVIC_InitStructure.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);

    /* SysTick 1ms 中断：作为空闲判断与动作执行的时基 */
    SysTick_Config(SystemCoreClock / 1000u);

    /* 状态清零 */
    s_last_byte = 0;
    s_idle_ms   = 0;
    s_pending   = 0;
}
