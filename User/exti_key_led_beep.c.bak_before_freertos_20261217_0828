/**
  ******************************************************************************
  * @file    exti_key_led_beep.c
  * @brief   野火指南者 STM32F103VET6：外部中断按键控制 RGB 七色灯 + 蜂鸣器
  * @note    这是"中断机制"模板：按键不轮询，KEY1/KEY2 分别触发 EXTI0/EXTI13。
  *          引脚依据《野火_指南者原理图_2020-05-06.pdf》：
  *            KEY1 = PA0，按下为高（外部下拉）
  *            KEY2 = PC13，按下为高（外部下拉）
  *            RGB  = PB5(R) / PB0(G) / PB1(B)，共阳极，低电平点亮
  *            BEEP = PA8，高电平响
  *
  *          功能：
  *            KEY1 按下：开启/关闭七色循环（红→绿→蓝→黄→青→品红→白）
  *            KEY2 按下：蜂鸣器响 200ms（由 SysTick 中断自动关闭，不阻塞）
  *
  *          实现要点：
  *            EXTI 中断只"记录按键并暂时屏蔽该线"，消抖与动作在 1ms SysTick
  *            中断中用状态机完成，不在中断里做阻塞延时，避免中断嵌套问题。
  *
  *          接入方法（不覆盖现有 main.c 时）：
  *            1. 把本文件加入 Keil 工程的 USER 组；
  *            2. 工程 stm32f10x_it.c 中删除空的 SysTick_Handler（若存在），
  *               否则本文件的 SysTick_Handler 会重复定义；
  *            3. main() 中调用 ExtiKeyLedBeep_Init()，然后 while(1) 即可。
  *          编码：GBK，Keil μVision5 中文注释不乱码。
  ******************************************************************************
  */
#include "exti_key_led_beep.h"
#include "misc.h"

/* ==================== 硬件引脚定义 ==================== */
#define KEY1_GPIO_PORT      GPIOA
#define KEY1_GPIO_CLK       RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PIN       GPIO_Pin_0          /* PA0 -> EXTI0 */
#define KEY1_EXTI_LINE      EXTI_Line0
#define KEY1_EXTI_IRQn      EXTI0_IRQn
#define KEY1_PORT_SOURCE    GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE     GPIO_PinSource0

#define KEY2_GPIO_PORT      GPIOC
#define KEY2_GPIO_CLK       RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PIN       GPIO_Pin_13         /* PC13 -> EXTI13 */
#define KEY2_EXTI_LINE      EXTI_Line13
#define KEY2_EXTI_IRQn      EXTI15_10_IRQn
#define KEY2_PORT_SOURCE    GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE     GPIO_PinSource13

#define RGB_GPIO_PORT       GPIOB
#define RGB_GPIO_CLK        RCC_APB2Periph_GPIOB
#define RGB_R_PIN           GPIO_Pin_5          /* PB5 */
#define RGB_G_PIN           GPIO_Pin_0          /* PB0 */
#define RGB_B_PIN           GPIO_Pin_1          /* PB1 */
#define RGB_MASK            (RGB_R_PIN | RGB_G_PIN | RGB_B_PIN)

#define BEEP_GPIO_PORT      GPIOA
#define BEEP_GPIO_CLK       RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN       GPIO_Pin_8          /* PA8 */

/* ==================== 参数 ==================== */
#define COLOR_HOLD_MS       500u                /* 每种颜色保持时间 */
#define BEEP_ON_MS          200u                /* 蜂鸣器响一声时长 */
#define KEY_DEBOUNCE_MS     50u                 /* 按键按下消抖时间 */
#define KEY_RELEASE_MAX_MS  1000u               /* 等待松手超时保护 */

/* 共阳极：位值为 1 表示该颜色引脚输出低电平（点亮） */
#define COLOR_RED           RGB_R_PIN
#define COLOR_GREEN         RGB_G_PIN
#define COLOR_BLUE          RGB_B_PIN
#define COLOR_YELLOW        (RGB_R_PIN | RGB_G_PIN)
#define COLOR_CYAN          (RGB_G_PIN | RGB_B_PIN)
#define COLOR_MAGENTA       (RGB_R_PIN | RGB_B_PIN)
#define COLOR_WHITE         RGB_MASK

static const uint16_t color_table[7] = {
    COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW,
    COLOR_CYAN, COLOR_MAGENTA, COLOR_WHITE
};

/* ==================== 内部状态 ==================== */
static volatile uint32_t g_ms_ticks;            /* 1ms 系统时基 */
static volatile uint32_t g_beep_off_ms;         /* 到此时刻关蜂鸣器，0=未启动 */
static volatile uint32_t g_next_color_ms;       /* 到此时刻切换下一颜色 */

static volatile uint8_t  g_color_running;       /* 七色循环是否运行 */
static volatile uint8_t  g_color_index;         /* 当前颜色索引 */

/* 按键状态机：0=空闲，1=按下消抖中，2=等待松手 */
static volatile uint8_t  g_key1_state;
static volatile uint8_t  g_key2_state;
static volatile uint16_t g_key1_cnt;
static volatile uint16_t g_key2_cnt;

/* ==================== 内部函数 ==================== */
static void RGB_SetColor(uint16_t on_pins)
{
    /* 共阳极：要点亮的引脚输出低，其余输出高 */
    RGB_GPIO_PORT->ODR = (uint16_t)((RGB_GPIO_PORT->ODR & ~RGB_MASK)
                                  | (RGB_MASK & (uint16_t)~on_pins));
}

static void RGB_TurnOff(void)
{
    RGB_GPIO_PORT->ODR |= RGB_MASK;              /* 全高 = 全灭 */
}

/* 重新使能被临时屏蔽的 EXTI 线，并清掉屏蔽期间残留的标志 */
static void EXTI_Reenable(uint32_t line)
{
    EXTI_ClearITPendingBit(line);
    EXTI->IMR |= line;
}

/* 启动七色循环（从红色开始，立即显示） */
static void ColorCycle_Start(void)
{
    g_color_running = 1u;
    g_color_index = 0u;
    RGB_SetColor(color_table[g_color_index]);
    g_color_index = 1u;
    g_next_color_ms = g_ms_ticks + COLOR_HOLD_MS;
}

/* 停止七色循环并灭灯 */
static void ColorCycle_Stop(void)
{
    g_color_running = 0u;
    RGB_TurnOff();
}

/* KEY1 确认按下后的动作 */
static void KEY1_Action(void)
{
    if (g_color_running) {
        ColorCycle_Stop();
    } else {
        ColorCycle_Start();
    }
}

/* KEY2 确认按下后的动作 */
static void KEY2_Action(void)
{
    BEEP_GPIO_PORT->BSRR = BEEP_GPIO_PIN;        /* 高电平响 */
    g_beep_off_ms = g_ms_ticks + BEEP_ON_MS;     /* 200ms 后由 SysTick 关闭 */
}

/* 1ms 按键状态机：消抖 + 等松手，完成后恢复 EXTI 监测 */
static void KEY_StateMachine(uint8_t *state, uint16_t *cnt,
                             GPIO_TypeDef* port, uint16_t pin,
                             uint32_t line, void (*action)(void))
{
    if (*state == 1u) {                          /* 按下消抖中 */
        if ((port->IDR & pin) == 0u) {           /* 抖动消失，判为干扰 */
            *state = 0u;
            EXTI_Reenable(line);
            return;
        }
        if (++(*cnt) >= KEY_DEBOUNCE_MS) {
            action();                            /* 确认有效按键，执行动作 */
            *state = 2u;                         /* 转入等待松手 */
            *cnt = 0u;
        }
    } else if (*state == 2u) {                   /* 等待松手 */
        if ((port->IDR & pin) == 0u || ++(*cnt) >= KEY_RELEASE_MAX_MS) {
            *state = 0u;
            *cnt = 0u;
            EXTI_Reenable(line);
        }
    }
}

/* ==================== 中断服务函数 ==================== */

/**
  * @brief SysTick 中断：1ms 时基，负责七色切换、蜂鸣器关闭与按键消抖
  */
void SysTick_Handler(void)
{
    g_ms_ticks++;

    /* 蜂鸣器定时关闭 */
    if (g_beep_off_ms != 0u &&
        (int32_t)(g_ms_ticks - g_beep_off_ms) >= 0) {
        BEEP_GPIO_PORT->BRR = BEEP_GPIO_PIN;     /* 低电平 = 不响 */
        g_beep_off_ms = 0u;
    }

    /* 七色灯自动切换 */
    if (g_color_running &&
        (int32_t)(g_ms_ticks - g_next_color_ms) >= 0) {
        g_next_color_ms = g_ms_ticks + COLOR_HOLD_MS;
        RGB_SetColor(color_table[g_color_index]);
        g_color_index = (uint8_t)((g_color_index + 1u) % 7u);
    }

    /* 按键状态机（非阻塞） */
    KEY_StateMachine(&g_key1_state, &g_key1_cnt,
                     KEY1_GPIO_PORT, KEY1_GPIO_PIN, KEY1_EXTI_LINE, KEY1_Action);
    KEY_StateMachine(&g_key2_state, &g_key2_cnt,
                     KEY2_GPIO_PORT, KEY2_GPIO_PIN, KEY2_EXTI_LINE, KEY2_Action);
}

/**
  * @brief EXTI0 中断：KEY1（PA0）上升沿，记录按键并屏蔽该线
  */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET) {
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);
        if (g_key1_state == 0u) {                /* 空闲才记录，避免重复触发 */
            g_key1_state = 1u;
            g_key1_cnt = 0u;
            EXTI->IMR &= ~KEY1_EXTI_LINE;        /* 暂时屏蔽，等松手后再开 */
        }
    }
}

/**
  * @brief EXTI15_10 中断：KEY2（PC13）上升沿，记录按键并屏蔽该线
  */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET) {
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
        if (g_key2_state == 0u) {
            g_key2_state = 1u;
            g_key2_cnt = 0u;
            EXTI->IMR &= ~KEY2_EXTI_LINE;
        }
    }
}

/* ==================== 对外接口 ==================== */

/**
  * @brief 初始化 KEY1/KEY2 外部中断、RGB、蜂鸣器及 1ms SysTick 时基
  */
void ExtiKeyLedBeep_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1) 时钟：AFIO（EXTI 复用）、GPIOA/B/C */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO | KEY1_GPIO_CLK |
                           KEY2_GPIO_CLK | RGB_GPIO_CLK | BEEP_GPIO_CLK, ENABLE);

    /* 2) KEY1(PA0) / KEY2(PC13)：浮空输入（按键外部下拉，按下为高） */
    GPIO_InitStructure.GPIO_Pin   = KEY1_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin   = KEY2_GPIO_PIN;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);

    /* 3) RGB(PB0/PB1/PB5)：推挽输出 50MHz，上电全灭 */
    GPIO_InitStructure.GPIO_Pin   = RGB_MASK;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_GPIO_PORT, &GPIO_InitStructure);
    RGB_TurnOff();

    /* 4) BEEP(PA8)：推挽输出 50MHz，上电不响 */
    GPIO_InitStructure.GPIO_Pin = BEEP_GPIO_PIN;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);
    BEEP_GPIO_PORT->BRR = BEEP_GPIO_PIN;

    /* 5) EXTI 线配置：上升沿触发（按键按下 = 高电平） */
    GPIO_EXTILineConfig(KEY1_PORT_SOURCE, KEY1_PIN_SOURCE);
    EXTI_InitStructure.EXTI_Line    = KEY1_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    GPIO_EXTILineConfig(KEY2_PORT_SOURCE, KEY2_PIN_SOURCE);
    EXTI_InitStructure.EXTI_Line    = KEY2_EXTI_LINE;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_Init(&EXTI_InitStructure);

    /* 6) NVIC：使能 EXTI0 / EXTI15_10 中断（抢占优先级 1） */
    NVIC_InitStructure.NVIC_IRQChannel                   = KEY1_EXTI_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0x01;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = KEY2_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);

    /* 7) 1ms 时基：SystemCoreClock 由 system_stm32f10x.c 配置为 72MHz */
    SysTick_Config(SystemCoreClock / 1000u);

    /* 8) 状态清零 */
    g_ms_ticks = 0u;
    g_beep_off_ms = 0u;
    g_next_color_ms = 0u;
    g_color_running = 0u;
    g_color_index = 0u;
    g_key1_state = 0u;
    g_key2_state = 0u;
    g_key1_cnt = 0u;
    g_key2_cnt = 0u;
}

/**
  * @brief 主循环可留空；所有动作由中断完成
  */
void ExtiKeyLedBeep_Process(void)
{
    /* 预留接口：当前所有逻辑由中断处理，主循环无需做事 */
}
