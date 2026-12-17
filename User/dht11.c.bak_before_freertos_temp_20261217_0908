/**
  ******************************************************************************
  * @file    dht11.c
  * @brief   DHT11 单总线驱动实现
  * @note    遵循奥松 DHT11 说明书 2022-12 版时序：
  *          起始主机拉低 20ms；响应低 83us + 高 87us；
  *          每位数据 = 54us 低 + (24us 高表示 0 / 71us 高表示 1)；
  *          一次 40bit：湿度整数/小数、温度整数/小数(含符号)、校验和。
  *          延时采用 SysTick 查询方式（HCLK=72MHz），不占用中断。
  ******************************************************************************
  */
#include "dht11.h"

/* ==================== 精确延时（SysTick 查询，不开启中断） ==================== */

/**
 * @brief  us 级延时，SysTick 时钟源强制为 HCLK(72MHz)
 */
static void DHT11_Delay_us(uint32_t us)
{
    uint32_t ticks;
    uint32_t ctrl;

    ticks = us * (SystemCoreClock / 1000000u);
    if (ticks == 0u) {
        ticks = 1u;
    }
    if (ticks > 0x00FFFFFFu) {
        ticks = 0x00FFFFFFu;
    }

    ctrl = SysTick->CTRL & ~SysTick_CTRL_ENABLE_Msk;
    SysTick->CTRL = ctrl;                              /* 关闭 */
    SysTick->LOAD = ticks;
    SysTick->VAL  = 0u;
    /* CLKSOURCE=1 选 HCLK，ENABLE=1 开启，TICKINT=0 不进中断 */
    SysTick->CTRL = ctrl | SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0u) {
    }

    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;         /* 关闭 */
}

/**
 * @brief  ms 级延时
 */
void DHT11_Delay_ms(uint16_t ms)
{
    while (ms--) {
        DHT11_Delay_us(1000u);
    }
}

/* ==================== 初始化 ==================== */

void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_OD;   /* 开漏 + 外部上拉 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);

    DHT11_DQ_OUT_HIGH();          /* 释放总线 */
    DHT11_Delay_ms(2000u);        /* 上电后等待 >=2s 稳定 */
}

/* ==================== 读取 40bit 数据 ==================== */

/**
 * @brief  读取一次温湿度
 * @param  data: 输出数据结构（校验失败时 raw[] 与解析字段同样有效，供诊断）
 * @retval DHT11_OK / DHT11_ERR_NO_RESPONSE / DHT11_ERR_CHECKSUM
 */
uint8_t DHT11_ReadData(DHT11_Data_TypeDef *data)
{
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    uint8_t i, j;
    uint16_t timeout;

    /* ---- 1. 起始信号：主机拉低 20ms（规格 18~30ms） ---- */
    DHT11_DQ_OUT_LOW();
    DHT11_Delay_ms(20u);
    DHT11_DQ_OUT_HIGH();
    DHT11_Delay_us(30u);          /* 释放总线 10~35us */

    /* ---- 2. 等待响应低电平(83us)：总线由高变低 ---- */
    timeout = 0u;
    while (DHT11_DQ_READ() != 0u) {
        if (++timeout > 300u) {
            return DHT11_ERR_NO_RESPONSE;
        }
        DHT11_Delay_us(1u);
    }

    /* ---- 3. 等待响应低电平结束(变高) ---- */
    timeout = 0u;
    while (DHT11_DQ_READ() == 0u) {
        if (++timeout > 300u) {
            return DHT11_ERR_NO_RESPONSE;
        }
        DHT11_Delay_us(1u);
    }

    /* ---- 4. 等待响应高电平(87us)结束(变低)，此后进入第一位数据 ----
       注意：缺少这一步会导致第一个数据位采到响应高电平，40bit 整体错位！ */
    timeout = 0u;
    while (DHT11_DQ_READ() != 0u) {
        if (++timeout > 300u) {
            return DHT11_ERR_NO_RESPONSE;
        }
        DHT11_Delay_us(1u);
    }

    /* ---- 5. 读取 40bit，高位在前，40us 采样点 ---- */
    for (i = 0u; i < 5u; i++) {
        for (j = 0u; j < 8u; j++) {
            /* 每位先有 50~58us 低电平，等待其结束（变高） */
            timeout = 0u;
            while (DHT11_DQ_READ() == 0u) {
                if (++timeout > 300u) {
                    return DHT11_ERR_NO_RESPONSE;
                }
                DHT11_Delay_us(1u);
            }

            /* 高电平期间采样：24us=0，71us=1，取 40us（居中容错） */
            DHT11_Delay_us(40u);
            buf[i] <<= 1;
            if (DHT11_DQ_READ() != 0u) {
                buf[i] |= 0x01u;
            }

            /* 等待本位剩余高电平结束，为下一位做准备（最后一位后总线释放） */
            timeout = 0u;
            while (DHT11_DQ_READ() != 0u) {
                if (++timeout > 300u) {
                    break;
                }
                DHT11_Delay_us(1u);
            }
        }
    }

    /* ---- 6. 填充原始数据与解析结果（校验失败也填，便于诊断） ---- */
    data->raw[0] = buf[0];
    data->raw[1] = buf[1];
    data->raw[2] = buf[2];
    data->raw[3] = buf[3];
    data->raw[4] = buf[4];

    data->humidity_int = buf[0];
    data->humidity_dec = buf[1];
    data->temp_int     = buf[2];
    data->temp_sign    = (uint8_t)((buf[3] & 0x80u) >> 7);
    data->temp_dec     = (uint8_t)(buf[3] & 0x7Fu);

    /* ---- 7. 校验和：前四字节之和等于第五字节 ---- */
    if ((buf[0] + buf[1] + buf[2] + buf[3]) != buf[4]) {
        return DHT11_ERR_CHECKSUM;
    }

    return DHT11_OK;
}
