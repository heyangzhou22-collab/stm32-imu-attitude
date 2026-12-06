/**
  ******************************************************************************
  * @file    i2c.c
  * @brief   I2C1 初始化：PB6 = SCL，PB7 = SDA，400kHz 快速模式
  *
  *          时钟推导：
  *            APB1 = 36MHz（PCLK1）
  *            I2C1 挂在 APB1 上，所以 CCR 按 36MHz 计算
  *            400kHz 时 CCR = 36MHz / (2 * 400kHz) = 45
  *          说明：F103 的 I2C 引脚是复用开漏，必须外部上拉。
  *                GY-521 模块板载 4.7k 上拉，直接用即可。
  ******************************************************************************
  */

#include "i2c.h"

I2C_HandleTypeDef hi2c1;

/**
  * @brief I2C1 初始化
  */
void MX_I2C1_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  hi2c1.Instance             = I2C1;
  hi2c1.Init.ClockSpeed      = 400000;
  hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1     = 0;
  hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2     = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 底层初始化（HAL 在 HAL_I2C_Init 内部回调）
  */
void HAL_I2C_MspInit(I2C_HandleTypeDef *hi2c)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (hi2c->Instance != I2C1)
  {
    return;
  }

  /* 打开 GPIOB 和 I2C1 时钟 */
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_I2C1_CLK_ENABLE();

  /* PB6 = I2C1_SCL, PB7 = I2C1_SDA，复用开漏输出 */
  GPIO_InitStruct.Pin   = GPIO_PIN_6 | GPIO_PIN_7;
  GPIO_InitStruct.Mode  = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

/**
  * @brief I2C1 底层反初始化
  */
void HAL_I2C_MspDeInit(I2C_HandleTypeDef *hi2c)
{
  if (hi2c->Instance != I2C1)
  {
    return;
  }

  __HAL_RCC_I2C1_CLK_DISABLE();
  HAL_GPIO_DeInit(GPIOB, GPIO_PIN_6 | GPIO_PIN_7);
}