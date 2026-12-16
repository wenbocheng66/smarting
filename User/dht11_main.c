/**
  ******************************************************************************
  * @file    dht11_main.c
  * @brief   DHT11 温湿度采集 + 串口打印主程序（配套 DHT11.uvprojx）
  * @note    系统时钟 72MHz；每 2.5s 通过 USART1(115200) 打印温湿度，
  *          在野火多功能调试助手查看。校验失败时打印原始字节便于诊断。
  ******************************************************************************
  */
#include "stm32f10x.h"
#include "dht11.h"
#include "usart1_print.h"
#include <stdio.h>

int main(void)
{
    DHT11_Data_TypeDef dht;
    uint8_t ret;

    USART1_Print_Init();
    DHT11_Init();                 /* 内含上电 2s 稳定等待 */

    printf("\r\n");
    printf("==========================================\r\n");
    printf("   DHT11 Temperature & Humidity Monitor\r\n");
    printf("   STM32F103 / PE6 / USART1 115200\r\n");
    printf("==========================================\r\n");

    while (1) {
        ret = DHT11_ReadData(&dht);

        printf("RAW: %02X %02X %02X %02X | CHK=%02X\r\n",
               dht.raw[0], dht.raw[1], dht.raw[2], dht.raw[3], dht.raw[4]);

        if (ret == DHT11_OK) {
            printf("Temp : %s%d.%d C\r\n",
                   (dht.temp_sign != 0u) ? "-" : "",
                   dht.temp_int, dht.temp_dec);
            printf("Humi : %d.%d %%RH\r\n",
                   dht.humidity_int, dht.humidity_dec);
        } else if (ret == DHT11_ERR_NO_RESPONSE) {
            printf("DHT11: No response, check wire on PE6!\r\n");
        } else {
            printf("DHT11: Checksum error, data discarded.\r\n");
        }
        printf("------------------------------------------\r\n");

        DHT11_Delay_ms(2500u);     /* 两次通信间隔 >=2s */
    }
}
