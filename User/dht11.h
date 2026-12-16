/**
  ******************************************************************************
  * @file    dht11.h
  * @brief   DHT11 温湿度传感器驱动（单总线）
  * @note    野火指南者：DHT11 数据脚接 PE6（DHT11/DS18B20 接口，带 2.7K 上拉）
  *          总线空闲为高电平；主机先拉低 >=18ms 发起起始信号。
  ******************************************************************************
  */
#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/* ---------------- 引脚配置（依据野火指南者原理图） ---------------- */
#define DHT11_GPIO_PORT      GPIOE
#define DHT11_GPIO_CLK       RCC_APB2Periph_GPIOE
#define DHT11_GPIO_PIN       GPIO_Pin_6          /* PE6 */

/* 开漏输出 + 外部上拉：输出高即释放总线；读 IDR 得到引脚真实电平 */
#define DHT11_DQ_OUT_HIGH()  (DHT11_GPIO_PORT->BSRR = DHT11_GPIO_PIN)
#define DHT11_DQ_OUT_LOW()   (DHT11_GPIO_PORT->BRR  = DHT11_GPIO_PIN)
#define DHT11_DQ_READ()      ((DHT11_GPIO_PORT->IDR & DHT11_GPIO_PIN) ? 1 : 0)

/* ---------------- 返回值 ---------------- */
#define DHT11_OK              0u   /* 读取成功 */
#define DHT11_ERR_NO_RESPONSE 1u   /* 传感器无响应 */
#define DHT11_ERR_CHECKSUM    2u   /* 校验和错误 */

/* ---------------- 数据结构 ---------------- */
typedef struct {
    uint8_t humidity_int;   /* 湿度整数部分，单位 %RH */
    uint8_t humidity_dec;   /* 湿度小数部分 */
    uint8_t temp_int;       /* 温度整数部分，单位 C */
    uint8_t temp_dec;       /* 温度小数部分（低 7 位） */
    uint8_t temp_sign;      /* 0 = 正温度，1 = 负温度（bit7） */
    uint8_t raw[5];         /* 原始 5 字节，用于诊断（校验失败也填充） */
} DHT11_Data_TypeDef;

/* ---------------- 接口函数 ---------------- */
void    DHT11_Init(void);
uint8_t DHT11_ReadData(DHT11_Data_TypeDef *data);
void    DHT11_Delay_ms(uint16_t ms);

#endif /* __DHT11_H */
