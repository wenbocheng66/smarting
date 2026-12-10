/**
 * key_led_beep.c：按键控制 RGB 七色灯 + 蜂鸣器模块（野火指南者 STM32F103VET6）
 * 依据原理图：野火_指南者原理图_2020-05-06.pdf
 *
 * 硬件连接：
 *   KEY1 -> PA0   按下=高电平（按键接 3V3，外部下拉）
 *   KEY2 -> PC13  按下=高电平（按键接 3V3，外部下拉）
 *   LED_R -> PB5  LED_G -> PB0  LED_B -> PB1 （共阳极，低电平点亮，高电平熄灭）
 *   BEEP  -> PA8  高电平响（NPN 三极管驱动）
 *
 * 修复说明（v2）：
 *   1) 软件延时按 72MHz 主频重新校准（原 8MHz 估值导致消抖失效）
 *   2) 按键消抖加强 + 松手超时保护
 *   3) 上电自检：红->绿->蓝 依次点亮，便于确认 RGB 硬件正常
 * 编码：GBK，适配 Keil uVision5 中文显示。
 */
#include "stm32f10x.h"
#include "key_led_beep.h"

/* ============ 引脚定义 ============ */
#define KEY1_PORT     GPIOA
#define KEY1_PIN      (1u << 0)        /* PA0 */
#define KEY2_PORT     GPIOC
#define KEY2_PIN      (1u << 13)       /* PC13 */
#define KEY_RCC_MASK  ((1u << 2) | (1u << 4))   /* APB2ENR: IOPAEN(bit2) | IOPCEN(bit4) */

#define LED_R_PIN     (1u << 5)        /* PB5 */
#define LED_G_PIN     (1u << 0)        /* PB0 */
#define LED_B_PIN     (1u << 1)        /* PB1 */
#define LED_MASK      (LED_R_PIN | LED_G_PIN | LED_B_PIN)
#define LED_RCC_MASK  (1u << 3)        /* APB2ENR: IOPBEN(bit3) */

#define BEEP_PORT     GPIOA
#define BEEP_PIN      (1u << 8)        /* PA8 */
#define BEEP_RCC_MASK (1u << 2)        /* APB2ENR: IOPAEN */

/* ============ 参数 ============ */
#define COLOR_HOLD_MS     800u         /* 每种颜色保持时间 */
#define BEEP_MS           200u         /* 蜂鸣器响一声时长 */
#define DEBOUNCE_MS       50u          /* 按键消抖时间(加大) */
#define SELFTEST_MS       400u         /* 上电自检每色点亮时间 */

/*
 * 软件延时校准：工程主频 72MHz。
 * volatile 空循环在 Keil -O0 下每次约 6 个周期，
 * 72000000 / 6 = 12000000 次/秒 => 1ms 约 12000 次。
 * 若发现节奏偏快/偏慢，可在此上下调整（例如 8000~20000）。
 */
#ifndef DELAY_LOOP_PER_MS
#define DELAY_LOOP_PER_MS   12000u
#endif

/* 七种颜色：数组内存放"要点亮"的引脚（低电平） */
#define C_RED       (LED_R_PIN)
#define C_GREEN     (LED_G_PIN)
#define C_BLUE      (LED_B_PIN)
#define C_YELLOW    (LED_R_PIN | LED_G_PIN)
#define C_CYAN      (LED_G_PIN  | LED_B_PIN)
#define C_MAGENTA   (LED_R_PIN | LED_B_PIN)
#define C_WHITE     (LED_R_PIN | LED_G_PIN | LED_B_PIN)

static const uint32_t color_tab[7] = {
    C_RED, C_GREEN, C_BLUE, C_YELLOW, C_CYAN, C_MAGENTA, C_WHITE
};

/* ============ 内部函数 ============ */
static void Delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--) {
        i = DELAY_LOOP_PER_MS;
        while (i--) {
            /* 空循环 */
        }
    }
}

/* 共阳极：on_pins 中的引脚输出低（点亮），其余输出高（熄灭） */
static void RGB_SetColor(uint32_t on_pins)
{
    GPIOB->ODR = (GPIOB->ODR & ~LED_MASK) | (LED_MASK & ~on_pins);
}

static void RGB_TurnOff(void)
{
    GPIOB->ODR |= LED_MASK;      /* 全高 = 全灭 */
}

/* 按键扫描：按下=高电平，加强消抖 + 松手超时保护 */
static uint8_t Key_Scan(GPIO_TypeDef* port, uint32_t pin)
{
    uint32_t timeout;

    if (port->IDR & pin) {
        Delay_ms(DEBOUNCE_MS);               /* 消抖 */
        if (port->IDR & pin) {               /* 确认确实按下 */
            timeout = 1000u;                 /* 松手超时保护，避免死等 */
            while ((port->IDR & pin) && timeout--) {
                Delay_ms(1u);
            }
            Delay_ms(DEBOUNCE_MS);           /* 松手消抖 */
            return 1u;                       /* 返回"按下一次" */
        }
    }
    return 0u;
}

/* ============ 对外接口 ============ */

/**
 * @brief  初始化按键、RGB 灯、蜂鸣器 GPIO，并做上电自检
 */
void KeyLedBeep_Init(void)
{
    /* 使能 GPIOA / GPIOB / GPIOC 时钟 */
    RCC->APB2ENR |= KEY_RCC_MASK | LED_RCC_MASK | BEEP_RCC_MASK;

    /* KEY1(PA0)、KEY2(PC13)：浮空输入（外部已有下拉电阻） */
    GPIOA->CRL &= ~(0xFu << (0u * 4u));
    GPIOA->CRL |=  (0x4u << (0u * 4u));       /* PA0 浮空输入 */
    GPIOC->CRH &= ~(0xFu << (5u * 4u));       /* PC13 -> CRH 第 5 组 */
    GPIOC->CRH |=  (0x4u << (5u * 4u));       /* PC13 浮空输入 */

    /* RGB(PB0/PB1/PB5)：推挽输出 50MHz */
    GPIOB->CRL &= ~((0xFu << (0u * 4u)) | (0xFu << (1u * 4u)) | (0xFu << (5u * 4u)));
    GPIOB->CRL |=  ((0x3u << (0u * 4u)) | (0x3u << (1u * 4u)) | (0x3u << (5u * 4u)));
    RGB_TurnOff();                             /* 上电全灭 */

    /* BEEP(PA8)：推挽输出 50MHz，初始关闭（低电平） */
    GPIOA->CRH &= ~(0xFu << (0u * 4u));        /* PA8 -> CRH 第 0 组 */
    GPIOA->CRH |=  (0x3u << (0u * 4u));
    BEEP_PORT->BRR = BEEP_PIN;                 /* 低电平 = 不响 */

    /* ---- 上电自检：红 -> 绿 -> 蓝 依次点亮 ----
       若上电看不到这三色，说明 RGB 硬件/引脚有问题；
       若能依次亮，再按 KEY1 测试七色功能。                     */
    RGB_SetColor(C_RED);    Delay_ms(SELFTEST_MS);
    RGB_SetColor(C_GREEN);  Delay_ms(SELFTEST_MS);
    RGB_SetColor(C_BLUE);   Delay_ms(SELFTEST_MS);
    RGB_TurnOff();
}

/**
 * @brief  主循环调用：处理按键与七色灯循环
 */
void KeyLedBeep_Process(void)
{
    static uint8_t led_on    = 0u;             /* 0=灭, 1=亮 */
    static uint8_t color_idx = 0u;             /* 当前颜色索引 */
    uint16_t t;

    /* ---- KEY1：开关七色灯 ---- */
    if (Key_Scan(KEY1_PORT, KEY1_PIN)) {
        led_on = (uint8_t)!led_on;
        if (led_on) {
            color_idx = 0u;                    /* 从红色开始 */
            RGB_SetColor(color_tab[color_idx]);
        } else {
            RGB_TurnOff();                     /* 熄灭 */
        }
    }

    /* ---- KEY2：蜂鸣器响一下 ---- */
    if (Key_Scan(KEY2_PORT, KEY2_PIN)) {
        BEEP_PORT->BSRR = BEEP_PIN;            /* 高电平响 */
        Delay_ms(BEEP_MS);
        BEEP_PORT->BRR = BEEP_PIN;             /* 关 */
    }

    /* ---- 七色灯自动循环（分小段延时，保证按键能及时响应） ---- */
    if (led_on) {
        for (t = 0u; t < (COLOR_HOLD_MS / 20u); t++) {
            Delay_ms(20u);
            /* 循环期间若检测到按键，提前退出，交回顶层处理 */
            if ((KEY1_PORT->IDR & KEY1_PIN) || (KEY2_PORT->IDR & KEY2_PIN)) {
                break;
            }
        }
        color_idx = (uint8_t)((color_idx + 1u) % 7u);
        RGB_SetColor(color_tab[color_idx]);
    }
}
