/**
  ******************************************************************************
  * @file    tim.h
  * @brief   TIM2 基本定时器：1 kHz 更新中断，作为整个工程的"时基"
  ******************************************************************************
  */

#ifndef __TIM_H
#define __TIM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim2;

/* 1 kHz 中断里自增的计数器，主循环读它算频率 */
extern volatile uint32_t g_tim2_ticks;

void MX_TIM2_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H */