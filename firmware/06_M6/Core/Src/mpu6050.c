/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 / GY-521 驱动实现
  *
  *          初始化顺序（数据手册 4.2 节）：
  *            1. PWR_MGMT_1 = 0x80 复位，等 100ms
  *            2. PWR_MGMT_1 = 0x01 选 X 轴陀螺 PLL 作时钟（比内部 8MHz 稳）
  *            3. SMPLRT_DIV = 9    采样率 = 1kHz / (1 + 9) = 100Hz
  *            4. CONFIG = 0x03     数字低通 44Hz
  *            5. GYRO_CONFIG = 0x08  量程 ±500°/s（灵敏度 65.5 LSB/(°/s)）
  *            6. ACCEL_CONFIG = 0x00 量程 ±2g（灵敏度 16384 LSB/g）
  *
  *          换算：
  *            acc(g)   = raw / 16384.0f
  *            gyro(°/s)= raw / 65.5f
  *            temp(°C) = raw / 340.0f + 36.53f
  ******************************************************************************
  */

#include "mpu6050.h"
#include "softi2c.h"

#define MPU6050_I2C_TIMEOUT  50U   /* ms */

static uint8_t MPU6050_WriteReg(uint8_t reg, uint8_t val)
{
  /* software I2C: PB8 = SCL, PB11 = SDA */
  return SoftI2C_Write((uint8_t)(MPU6050_ADDR >> 1), reg, &val, 1);
}

static uint8_t MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint16_t len)
{
  /* software I2C: PB8 = SCL, PB11 = SDA */
  return SoftI2C_Read((uint8_t)(MPU6050_ADDR >> 1), reg, buf, len);
}

static uint8_t g_bad_reg = 0;   /* 回读校验失败的寄存器，0 = 全部通过 */

/**
  * @brief 写后回读校验
  *
  * 为什么必须做这件事：WHO_AM_I 的**出厂默认值本身就是 0x68**，
  * 所以"读到 0x68"完全不能证明芯片活着。实测踩过：用 GPIO(PA10) 给模块供电，
  * LDO 欠压复位循环，初始化居然全部"通过"，但采样数据全是 0。
  * 因此要验"寄存器能被改写"——只用出厂不是默认值的寄存器当判据。
  *
  * @retval MPU6050_OK / MPU6050_ERR_I2C / MPU6050_ERR_VERIFY
  */
static uint8_t MPU6050_VerifyReg(uint8_t reg, uint8_t expect)
{
  uint8_t v = 0;

  if (MPU6050_ReadRegs(reg, &v, 1) != 0)
  {
    g_bad_reg = reg;
    return MPU6050_ERR_I2C;
  }
  if (v != expect)
  {
    g_bad_reg = reg;
    return MPU6050_ERR_VERIFY;
  }
  return MPU6050_OK;
}

uint8_t MPU6050_LastBadReg(void)
{
  return g_bad_reg;
}
uint8_t MPU6050_WhoAmI(void)
{
  uint8_t id = 0;

  if (MPU6050_ReadRegs(MPU6050_REG_WHO_AM_I, &id, 1) != 0)
  {
    return 0;
  }
  return id;
}

/**
  * @brief 初始化传感器
  * @retval MPU6050_OK / MPU6050_ERR_I2C / MPU6050_ERR_WHOAMI
  */
uint8_t MPU6050_Init(void)
{
  uint8_t id;
  uint8_t r;

  /* 先确认芯片在总线上（这一步失败通常是接线或供电问题） */
  id = MPU6050_WhoAmI();
  if (id != 0x68)
  {
    /* 传输中途被拔线时，从机会停在半个字节里死拽 SDA，
       之后所有 START 都无效。先打 9 个 SCL 时钟 + STOP 把它放开，再探一次。
       成功的话线松一下也能自愈，不用人工给模块断电。 */
    SoftI2C_BusRecover();
    HAL_Delay(2);
    id = MPU6050_WhoAmI();
  }
  if (id == 0)
  {
    return MPU6050_ERR_I2C;
  }
  if (id != 0x68)
  {
    return MPU6050_ERR_WHOAMI;
  }

  /* 软复位后等待内部寄存器稳定 */
  if (MPU6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x80) != 0)
  {
    return MPU6050_ERR_I2C;
  }
  HAL_Delay(100);

  /* 唤醒 + 时钟源选 X 轴陀螺 PLL */
  if (MPU6050_WriteReg(MPU6050_REG_PWR_MGMT_1, 0x01) != 0) { return MPU6050_ERR_I2C; }
  HAL_Delay(10);

  if (MPU6050_WriteReg(MPU6050_REG_SMPLRT_DIV,   9)    != 0) { return MPU6050_ERR_I2C; }
  if (MPU6050_WriteReg(MPU6050_REG_CONFIG,       0x03) != 0) { return MPU6050_ERR_I2C; }
  if (MPU6050_WriteReg(MPU6050_REG_GYRO_CONFIG,  0x08) != 0) { return MPU6050_ERR_I2C; }
  if (MPU6050_WriteReg(MPU6050_REG_ACCEL_CONFIG, 0x00) != 0) { return MPU6050_ERR_I2C; }

  /* 写后回读校验：这三个期望值都不是出厂默认，读回来对不上就说明芯片没真活。
     单靠 WHO_AM_I == 0x68 是假阳性（默认值就是 0x68），必须验"能被改写"。 */
  g_bad_reg = 0;
  r = MPU6050_VerifyReg(MPU6050_REG_PWR_MGMT_1,  0x01);
  if (r != MPU6050_OK) { return r; }
  r = MPU6050_VerifyReg(MPU6050_REG_SMPLRT_DIV,  9);
  if (r != MPU6050_OK) { return r; }
  r = MPU6050_VerifyReg(MPU6050_REG_GYRO_CONFIG, 0x08);
  if (r != MPU6050_OK) { return r; }

  HAL_Delay(10);
  return MPU6050_OK;
}

/**
  * @brief 一次性读 14 字节：加速度 6 + 温度 2 + 陀螺 6（从 0x3B 开始）
  */
uint8_t MPU6050_ReadRaw(int16_t *acc, int16_t *gyro, int16_t *temp)
{
  uint8_t buf[14];

  if (MPU6050_ReadRegs(MPU6050_REG_ACCEL_XOUT_H, buf, 14) != 0)
  {
    return 1;
  }

  acc[0] = (int16_t)((buf[0]  << 8) | buf[1]);
  acc[1] = (int16_t)((buf[2]  << 8) | buf[3]);
  acc[2] = (int16_t)((buf[4]  << 8) | buf[5]);
  *temp  = (int16_t)((buf[6]  << 8) | buf[7]);
  gyro[0] = (int16_t)((buf[8]  << 8) | buf[9]);
  gyro[1] = (int16_t)((buf[10] << 8) | buf[11]);
  gyro[2] = (int16_t)((buf[12] << 8) | buf[13]);

  return 0;
}

/**
  * @brief 读一帧并换算成物理量
  */
uint8_t MPU6050_ReadData(MPU6050_Data_t *out)
{
  int16_t acc[3], gyro[3], temp;

  if (MPU6050_ReadRaw(acc, gyro, &temp) != 0)
  {
    return 1;
  }

  out->acc_x  = (float)acc[0]  / 16384.0f;
  out->acc_y  = (float)acc[1]  / 16384.0f;
  out->acc_z  = (float)acc[2]  / 16384.0f;
  out->gyro_x = (float)gyro[0] / 65.5f;
  out->gyro_y = (float)gyro[1] / 65.5f;
  out->gyro_z = (float)gyro[2] / 65.5f;
  out->temp_c = (float)temp    / 340.0f + 36.53f;

  return 0;
}