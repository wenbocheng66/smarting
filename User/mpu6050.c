/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 6-axis IMU driver (software I2C) + shake-to-step counter.
  * @note    I2C1 pins PB6(SCL)/PB7(SDA), bit-banged. DWT cycle counter is used
  *          for microsecond delays so SysTick stays owned by FreeRTOS.
  *          A "step" is counted on one shake: accel magnitude deviates from
  *          1g beyond STEP_ON_MG, then settles below STEP_OFF_MG for a while.
  ******************************************************************************
  */
#include "mpu6050.h"
#include "FreeRTOS.h"
#include "task.h"
#include <math.h>

/* Cortex-M3 DWT / CoreDebug registers (not in this old CMSIS file). */
#define DWT_CTRL_REG     ( *( volatile uint32_t * ) 0xE0001000UL )
#define DWT_CYCCNT_REG   ( *( volatile uint32_t * ) 0xE0001004UL )
#define DEMCR_REG        ( *( volatile uint32_t * ) 0xE000EDFCUL )
#define DEMCR_TRCENA     ( 1UL << 24 )
#define DWT_CYCCNTENA    ( 1UL << 0 )

/* MPU6050 registers used here. */
#define MPU_REG_WHO_AM_I     0x75u
#define MPU_REG_PWR_MGMT_1   0x6Bu
#define MPU_REG_ACCEL_CFG    0x1Cu
#define MPU_REG_GYRO_CFG     0x1Bu
#define MPU_REG_ACCEL_XOUT_H 0x3Bu

/* -------------------- DWT microsecond delay -------------------- */
static void MPU_Delay_us( uint32_t us )
{
    uint32_t start = DWT_CYCCNT_REG;
    uint32_t ticks = us * ( SystemCoreClock / 1000000u );

    while ( ( DWT_CYCCNT_REG - start ) < ticks ) {
    }
}

/* -------------------- software I2C primitives -------------------- */
static void MPU_SDA_Input( void )
{
    GPIO_InitTypeDef g;
    g.GPIO_Pin  = MPU_SDA_PIN;
    g.GPIO_Mode = GPIO_Mode_IPU;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( MPU_I2C_PORT, &g );
}

static void MPU_SDA_Output( void )
{
    GPIO_InitTypeDef g;
    g.GPIO_Pin  = MPU_SDA_PIN;
    g.GPIO_Mode = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( MPU_I2C_PORT, &g );
}

static void I2C_Start( void )
{
    MPU_SDA_Output();
    MPU_SDA_HIGH();
    MPU_SCL_HIGH();
    MPU_Delay_us( 4u );
    MPU_SDA_LOW();
    MPU_Delay_us( 4u );
    MPU_SCL_LOW();
}

static void I2C_Stop( void )
{
    MPU_SDA_Output();
    MPU_SDA_LOW();
    MPU_SCL_LOW();
    MPU_Delay_us( 4u );
    MPU_SCL_HIGH();
    MPU_Delay_us( 4u );
    MPU_SDA_HIGH();
}

/* Returns 0 if ACK received, 1 if NACK. */
static uint8_t I2C_WaitAck( void )
{
    uint8_t ack;
    MPU_SDA_Input();             /* release SDA, let slave drive ACK */
    MPU_Delay_us( 2u );
    MPU_SCL_HIGH();
    MPU_Delay_us( 4u );
    ack = ( uint8_t ) MPU_SDA_READ();
    MPU_SCL_LOW();
    MPU_Delay_us( 2u );
    MPU_SDA_Output();
    return ack;                  /* 0 = ACK */
}

static void I2C_SendByte( uint8_t byte )
{
    uint8_t i;
    MPU_SDA_Output();
    for ( i = 0u; i < 8u; i++ ) {
        if ( ( byte >> ( 7u - i ) ) & 0x01u ) {
            MPU_SDA_HIGH();
        } else {
            MPU_SDA_LOW();
        }
        MPU_Delay_us( 2u );
        MPU_SCL_HIGH();
        MPU_Delay_us( 4u );
        MPU_SCL_LOW();
    }
}

/* Read one byte; send ACK if ack=1, NACK if ack=0. */
static uint8_t I2C_ReadByte( uint8_t ack )
{
    uint8_t i;
    uint8_t byte = 0u;

    MPU_SDA_Input();
    for ( i = 0u; i < 8u; i++ ) {
        MPU_SCL_HIGH();
        MPU_Delay_us( 4u );
        byte = ( uint8_t ) ( ( byte << 1 ) | ( uint8_t ) MPU_SDA_READ() );
        MPU_SCL_LOW();
        MPU_Delay_us( 2u );
    }
    MPU_SDA_Output();
    if ( ack ) {
        MPU_SDA_LOW();           /* ACK */
    } else {
        MPU_SDA_HIGH();          /* NACK */
    }
    MPU_Delay_us( 2u );
    MPU_SCL_HIGH();
    MPU_Delay_us( 4u );
    MPU_SCL_LOW();
    return byte;
}

/* -------------------- register access -------------------- */
static void MPU_WriteReg( uint8_t reg, uint8_t data )
{
    I2C_Start();
    I2C_SendByte( MPU6050_WADDR );
    I2C_WaitAck();
    I2C_SendByte( reg );
    I2C_WaitAck();
    I2C_SendByte( data );
    I2C_WaitAck();
    I2C_Stop();
}

static uint8_t MPU_ReadReg( uint8_t reg )
{
    uint8_t value;
    I2C_Start();
    I2C_SendByte( MPU6050_WADDR );
    I2C_WaitAck();
    I2C_SendByte( reg );
    I2C_WaitAck();
    I2C_Start();                 /* repeated start */
    I2C_SendByte( MPU6050_RADDR );
    I2C_WaitAck();
    value = I2C_ReadByte( 0u );  /* NACK */
    I2C_Stop();
    return value;
}

static uint8_t MPU_ReadBytes( uint8_t reg, uint8_t *buf, uint8_t len )
{
    uint8_t i;
    I2C_Start();
    I2C_SendByte( MPU6050_WADDR );
    if ( I2C_WaitAck() ) { I2C_Stop(); return 0u; }
    I2C_SendByte( reg );
    if ( I2C_WaitAck() ) { I2C_Stop(); return 0u; }
    I2C_Start();
    I2C_SendByte( MPU6050_RADDR );
    if ( I2C_WaitAck() ) { I2C_Stop(); return 0u; }
    for ( i = 0u; i < len; i++ ) {
        buf[ i ] = I2C_ReadByte( ( uint8_t ) ( i < ( len - 1u ) ) );
    }
    I2C_Stop();
    return 1u;
}

/* -------------------- public driver API -------------------- */
void MPU6050_Init( void )
{
    GPIO_InitTypeDef g;

    /* Enable DWT cycle counter (idempotent; DHT11/XPT also enable it). */
    DEMCR_REG |= DEMCR_TRCENA;
    DWT_CYCCNT_REG = 0u;
    DWT_CTRL_REG |= DWT_CYCCNTENA;

    RCC_APB2PeriphClockCmd( MPU_I2C_CLK, ENABLE );

    g.GPIO_Pin  = MPU_SCL_PIN | MPU_SDA_PIN;
    g.GPIO_Mode = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( MPU_I2C_PORT, &g );
    MPU_SCL_HIGH();
    MPU_SDA_HIGH();

    /* Reset then wake the device, select +/-2g accel and +/-250dps gyro. */
    MPU_WriteReg( MPU_REG_PWR_MGMT_1, 0x80u );   /* device reset */
    MPU_Delay_us( 50000u );
    MPU_WriteReg( MPU_REG_PWR_MGMT_1, 0x00u );   /* wake, internal clock */
    MPU_WriteReg( MPU_REG_ACCEL_CFG, 0x00u );    /* +/-2g  -> 16384 LSB/g */
    MPU_WriteReg( MPU_REG_GYRO_CFG, 0x00u );     /* +/-250 dps */
    MPU_Delay_us( 10000u );
}

uint8_t MPU6050_ReadID( void )
{
    return MPU_ReadReg( MPU_REG_WHO_AM_I );
}

uint8_t MPU6050_ReadAccel( int16_t *ax, int16_t *ay, int16_t *az )
{
    uint8_t buf[ 6 ];
    int16_t x, y, z;

    if ( !MPU_ReadBytes( MPU_REG_ACCEL_XOUT_H, buf, 6u ) ) {
        return 0u;
    }
    x = ( int16_t ) ( ( ( uint16_t ) buf[ 0 ] << 8 ) | buf[ 1 ] );
    y = ( int16_t ) ( ( ( uint16_t ) buf[ 2 ] << 8 ) | buf[ 3 ] );
    z = ( int16_t ) ( ( ( uint16_t ) buf[ 4 ] << 8 ) | buf[ 5 ] );
    *ax = x;
    *ay = y;
    *az = z;
    return 1u;
}

float MPU6050_ReadAccelG( void )
{
    int16_t ax, ay, az;
    float g;

    if ( !MPU6050_ReadAccel( &ax, &ay, &az ) ) {
        return -1.0f;            /* I2C error marker */
    }
    g = sqrtf( ( float ) ax * ( float ) ax +
               ( float ) ay * ( float ) ay +
               ( float ) az * ( float ) az ) / MPU_ACCEL_SENS;
    return g;
}

/* -------------------- shake-to-step state machine -------------------- */
static volatile uint32_t s_steps   = 0u;
static uint8_t  s_state            = 0u;   /* 0 = idle, 1 = shaking */
static uint32_t s_t_enter          = 0u;   /* ms when shake started */
static uint32_t s_t_quiet          = 0u;   /* ms when accel first settled */
static uint32_t s_t_lock           = 0u;   /* ms of last counted step */

static uint32_t NowMs( void )
{
    return ( xTaskGetTickCount() * 1000u ) / configTICK_RATE_HZ;
}

uint32_t MPU6050_GetSteps( void )
{
    return s_steps;
}

void MPU6050_ResetSteps( void )
{
    s_steps  = 0u;
    s_state  = 0u;
    s_t_quiet = 0u;
}

/* Call periodically (~10-20ms). Returns 1 when a new step was counted. */
uint8_t MPU6050_StepUpdate( void )
{
    float g;
    float dev;
    uint32_t now = NowMs();

    g = MPU6050_ReadAccelG();
    if ( g < 0.0f ) {
        return 0u;               /* I2C read failed this cycle */
    }

    dev = g - 1.0f;
    if ( dev < 0.0f ) {
        dev = -dev;              /* |g - 1g| */
    }

    if ( s_state == 0u ) {
        /* Idle: a shake begins when deviation exceeds the ON threshold,
         * provided the lock time since the last step has elapsed. */
        if ( ( dev > STEP_ON_MG ) && ( ( now - s_t_lock ) >= STEP_LOCK_MS ) ) {
            s_state   = 1u;
            s_t_enter = now;
            s_t_quiet = 0u;
        }
    } else {
        /* Shaking: require the accel to settle below OFF threshold for
         * STEP_HOLD_MS to confirm the shake has ended. */
        if ( dev < STEP_OFF_MG ) {
            if ( s_t_quiet == 0u ) {
                s_t_quiet = now;
            } else if ( ( now - s_t_quiet ) >= STEP_HOLD_MS ) {
                s_steps++;
                s_t_lock  = now;
                s_state   = 0u;
                s_t_quiet = 0u;
                return 1u;
            }
        } else {
            s_t_quiet = 0u;      /* still moving: reset settle timer */
        }
        /* Safety: a shake lasting >2s is force-closed to avoid a stuck state. */
        if ( ( now - s_t_enter ) > 2000u ) {
            s_state   = 0u;
            s_t_quiet = 0u;
            s_t_lock  = now;
        }
    }
    return 0u;
}
