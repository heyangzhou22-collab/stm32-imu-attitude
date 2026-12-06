/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f1xx_hal_msp.c
  * @brief   HAL 底层初始化（MSP）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

void HAL_MspInit(void)
{
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_RCC_PWR_CLK_ENABLE();

  /* 关闭 JTAG，保留 SWD（释放 PB3/PB4/PA15，SWD 下载口仍可用） */
  __HAL_AFIO_REMAP_SWJ_NOJTAG();
}