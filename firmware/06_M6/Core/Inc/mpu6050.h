/**
  ******************************************************************************
  * @file    mpu6050.h
  * @brief   MPU6050 / GY-521 六轴传感器驱动（I2C1，地址 0x68）
  *
  *          接线：
  *            VCC -> 3V3      GND -> GND
  *            SCL -> PB6      SDA -> PB7
  *            AD0 -> GND（或悬空，地址都是 0x68）
  ******************************************************************************
  */

#ifndef __MPU6050_H
#define __MPU6050_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 7 位地址 0x68，HAL 需要左移一位 */
#define MPU6050_ADDR        (0x68 << 1)

/* 关键寄存器 */
#define MPU6050_REG_SMPLRT_DIV   0x19
#define MPU6050_REG_CONFIG       0x1A
#define MPU6050_REG_GYRO_CONFIG  0x1B
#define MPU6050_REG_ACCEL_CONFIG 0x1C
#define MPU6050_REG_ACCEL_XOUT_H 0x3B
#define MPU6050_REG_PWR_MGMT_1   0x6B
#define MPU6050_REG_WHO_AM_I     0x75

/* 返回值 */
#define MPU6050_OK           0
#define MPU6050_ERR_I2C      1   /* 总线读写失败 */
#define MPU6050_ERR_WHOAMI   2   /* 芯片 ID 不对 */
#define MPU6050_ERR_VERIFY   3   /* ID 对但寄存器写不进去：欠压/挂死 */

/**
  * @brief 一帧传感器数据（已换算成物理量）
  */
typedef struct
{
  float acc_x;   /* 单位 g（1g = 9.80665 m/s^2） */
  float acc_y;
  float acc_z;
  float gyro_x;  /* 单位 °/s */
  float gyro_y;
  float gyro_z;
  float temp_c;  /* 芯片温度，单位 °C */
} MPU6050_Data_t;

uint8_t MPU6050_Init(void);
uint8_t MPU6050_WhoAmI(void);
uint8_t MPU6050_LastBadReg(void);   /* 回读校验失败的那个寄存器地址，0 表示没失败 */
uint8_t MPU6050_ReadRaw(int16_t *acc, int16_t *gyro, int16_t *temp);
uint8_t MPU6050_ReadData(MPU6050_Data_t *out);

#ifdef __cplusplus
}
#endif

#endif /* __MPU6050_H */