#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f10x.h"

/* Fire STM32F103 "Zhinanzhe" board I2C1 pins (on-board, also used for EEPROM):
 *   SCL = PB6, SDA = PB7.
 * Software (bit-banged) I2C is used so no peripheral/remap conflicts.
 * If the MPU6050 module is wired to other pins, change the macros below. */
#define MPU_I2C_CLK           RCC_APB2Periph_GPIOB
#define MPU_I2C_PORT          GPIOB
#define MPU_SCL_PIN           GPIO_Pin_6
#define MPU_SDA_PIN           GPIO_Pin_7

#define MPU_SCL_HIGH()        GPIO_SetBits( MPU_I2C_PORT, MPU_SCL_PIN )
#define MPU_SCL_LOW()         GPIO_ResetBits( MPU_I2C_PORT, MPU_SCL_PIN )
#define MPU_SDA_HIGH()        GPIO_SetBits( MPU_I2C_PORT, MPU_SDA_PIN )
#define MPU_SDA_LOW()         GPIO_ResetBits( MPU_I2C_PORT, MPU_SDA_PIN )
#define MPU_SDA_READ()        GPIO_ReadInputDataBit( MPU_I2C_PORT, MPU_SDA_PIN )

/* MPU6050 I2C address: AD0 tied low -> 0x68 (most modules). If AD0 is high,
 * change to 0x69. */
#define MPU6050_ADDR          0x68u
#define MPU6050_WADDR         ( ( uint8_t ) ( MPU6050_ADDR << 1 ) )
#define MPU6050_RADDR         ( ( uint8_t ) ( ( MPU6050_ADDR << 1 ) | 0x01u ) )

/* Accelerometer full-scale: +/-2g -> 16384 LSB/g */
#define MPU_ACCEL_SENS        16384.0f

/* ---- Shake-to-step tuning (tune these if steps are too sensitive/late) ----
 * A "step" is one shake: accel vector magnitude deviates from 1g beyond
 * STEP_ON_MG, then returns below STEP_OFF_MG. STEP_HOLD_MS is the minimum
 * quiet time to confirm the shake has ended; STEP_LOCK_MS prevents one
 * continuous shake from counting more than once. */
#define STEP_ON_MG            0.35f      /* start of a shake (g away from 1g) */
#define STEP_OFF_MG           0.20f      /* end of a shake */
#define STEP_HOLD_MS          120u       /* quiet duration to confirm end */
#define STEP_LOCK_MS          350u       /* min interval between two steps */

void MPU6050_Init( void );
uint8_t MPU6050_ReadID( void );                 /* returns WHO_AM_I (0x68 expected) */
uint8_t MPU6050_ReadAccel( int16_t *ax, int16_t *ay, int16_t *az );
float MPU6050_ReadAccelG( void );               /* accel vector magnitude in g */
uint32_t MPU6050_GetSteps( void );
void MPU6050_ResetSteps( void );
uint8_t MPU6050_StepUpdate( void );              /* call every ~10-20ms; 1=new step */

#endif /* __MPU6050_H */
