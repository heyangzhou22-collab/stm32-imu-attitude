/**
  ******************************************************************************
  * @file    i2c.h
  * @brief   I2C1 初始化（PB6 = SCL, PB7 = SDA, 400kHz 快速模式）
  ******************************************************************************
  */

#ifndef __I2C_H
#define __I2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern I2C_HandleTypeDef hi2c1;

void MX_I2C1_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __I2C_H */