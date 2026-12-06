/**
  ******************************************************************************
  * @file    tim.c
  * @brief   TIM2 基本定时器，1 kHz 更新中断
  *
  *          时钟推导（重点）：
  *            HSE 8MHz -> PLL x9 -> SYSCLK 72MHz
  *            AHB 不分频 -> HCLK 72MHz
  *            APB1 二分频 -> PCLK1 36MHz
  *            但 APB1 分频系数 != 1 时，定时器时钟 = PCLK1 x 2 = 72MHz
  *          所以 TIM2 输入时钟 = 72MHz：
  *            PSC = 72 - 1        -> 计数频率 1MHz（每 1us 加一）
  *            ARR = 1000 - 1      -> 每 1000 次溢出一次 = 1ms = 1kHz
  ******************************************************************************
  */

#include "tim.h"

TIM_HandleTypeDef htim2;

volatile uint32_t g_tim2_ticks = 0;

/**
  * @brief TIM2 初始化并启动更新中断
  */
void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef  sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig      = {0};

  __HAL_RCC_TIM2_CLK_ENABLE();

  htim2.Instance               = TIM2;
  htim2.Init.Prescaler         = 72 - 1;      /* 72MHz / 72 = 1MHz */
  htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim2.Init.Period            = 1000 - 1;    /* 1MHz / 1000 = 1kHz */
  htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /* 打开 NVIC 里的 TIM2 中断
     注意：HAL_TIM_Base_Start_IT 只置 DIER 的 UIE 位，
     NVIC 使能必须在 MSP 里做（CubeMX 会生成 HAL_TIM_Base_MspInit）。
     这里没有用 CubeMX，所以手工补上，否则中断永远不会进。 */
  HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(TIM2_IRQn);

  /* 启动计数并开更新中断 */
  if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief 定时器更新中断回调（HAL 在 TIM2_IRQHandler 里调用）
  *        注意：中断里只做计数，不打印、不延时
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    g_tim2_ticks++;
  }
}