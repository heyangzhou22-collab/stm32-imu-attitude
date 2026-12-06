/**
  ******************************************************************************
  * @file    attitude.c
  * @brief   M5 姿态解算：一阶互补滤波
  *
  *          思路：
  *            加速度计能给出"绝对"的 roll/pitch（重力方向），但抖动大、动态时不准；
  *            陀螺积分平滑、动态准，但会累积漂移。
  *            两者加权融合：angle = α*(angle + gyro*dt) + (1-α)*angle_acc
  *
  *          yaw 没有磁力计可参考，只能积分陀螺，温度漂移和零偏会让它慢慢跑掉，
  *          这是硬件限制，不是算法 bug。校准零偏后 1 分钟漂移量通常在几度以内。
  ******************************************************************************
  */

#include "attitude.h"
#include <math.h>

#define RAD_TO_DEG   57.295779513f

static float s_roll;        /* 当前 roll，° */
static float s_pitch;       /* 当前 pitch，° */
static float s_yaw;         /* 当前 yaw，° */

static float s_bias_x;      /* 陀螺零偏，°/s */
static float s_bias_y;
static float s_bias_z;

static uint8_t s_inited;    /* 0 = 还没用加速度计初始化过 */

void Attitude_Init(void)
{
  s_roll   = 0.0f;
  s_pitch  = 0.0f;
  s_yaw    = 0.0f;
  s_inited = 0;
}

void Attitude_SetGyroBias(float bx, float by, float bz)
{
  s_bias_x = bx;
  s_bias_y = by;
  s_bias_z = bz;
}

void Attitude_Update(float ax, float ay, float az,
                     float gx, float gy, float gz, float dt)
{
  float roll_acc;
  float pitch_acc;

  /* 1. 用重力方向算绝对倾角 */
  roll_acc  = atan2f(ay, az) * RAD_TO_DEG;
  pitch_acc = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;

  /* 加速度计失灵（自由落体或没数据）时不要用它修正，否则角度会被拉飞 */
  if ((ax == 0.0f) && (ay == 0.0f) && (az == 0.0f))
  {
    roll_acc  = s_roll;
    pitch_acc = s_pitch;
  }

  /* 2. 首帧直接用加速度计定位，避免从 0 慢慢爬 */
  if (!s_inited)
  {
    s_roll   = roll_acc;
    s_pitch  = pitch_acc;
    s_yaw    = 0.0f;
    s_inited = 1;
    return;
  }

  /* 3. 互补滤波：陀螺积分做预测，加速度计做缓慢修正 */
  s_roll  = ATTITUDE_ALPHA * (s_roll  + (gx - s_bias_x) * dt)
          + (1.0f - ATTITUDE_ALPHA) * roll_acc;
  s_pitch = ATTITUDE_ALPHA * (s_pitch + (gy - s_bias_y) * dt)
          + (1.0f - ATTITUDE_ALPHA) * pitch_acc;

  /* 4. yaw 只能积分，无外部参考 */
  s_yaw += (gz - s_bias_z) * dt;

  /* 5. 角度归一化到 -180 ~ +180 */
  if (s_roll  >  180.0f) { s_roll  -= 360.0f; }
  if (s_roll  < -180.0f) { s_roll  += 360.0f; }
  if (s_pitch >  180.0f) { s_pitch -= 360.0f; }
  if (s_pitch < -180.0f) { s_pitch += 360.0f; }
  if (s_yaw   >  180.0f) { s_yaw   -= 360.0f; }
  if (s_yaw   < -180.0f) { s_yaw   += 360.0f; }
}

float Attitude_Roll(void)
{
  return s_roll;
}

float Attitude_Pitch(void)
{
  return s_pitch;
}

float Attitude_Yaw(void)
{
  return s_yaw;
}