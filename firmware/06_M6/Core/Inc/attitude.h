/**
  ******************************************************************************
  * @file    attitude.h
  * @brief   M5 姿态解算：互补滤波（加速度计修正 + 陀螺积分）
  *
  *          坐标约定（MPU6050 模块水平放置、芯片面朝上）：
  *            roll  = 绕 X 轴，右倾为正（°）
  *            pitch = 绕 Y 轴，抬头为正（°）
  *            yaw   = 绕 Z 轴，逆时针为正（°），**没有磁力计，只会漂**
  ******************************************************************************
  */

#ifndef __ATTITUDE_H
#define __ATTITUDE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 互补滤波系数：0.98 表示每帧信任陀螺 98%、信任加速度计 2%
   dt=10ms 时对应时间常数约 0.5s，兼顾"跟手"和"抗抖" */
#define ATTITUDE_ALPHA        0.98f

/* 清空状态，下一次 Update 直接用加速度计的值初始化角度 */
void Attitude_Init(void);

/* 设置陀螺零偏（单位 °/s），静止校准后调用一次，能显著减小 yaw 漂移 */
void Attitude_SetGyroBias(float bx, float by, float bz);

/* 输入：加速度 g、角速度 °/s、采样周期 s。建议 100Hz 调用 */
void Attitude_Update(float ax, float ay, float az,
                     float gx, float gy, float gz, float dt);

float Attitude_Roll(void);
float Attitude_Pitch(void);
float Attitude_Yaw(void);

#ifdef __cplusplus
}
#endif

#endif /* __ATTITUDE_H */