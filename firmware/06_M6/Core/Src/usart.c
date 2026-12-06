/**
  ******************************************************************************
  * @file    usart.c
  * @brief   USART1 初始化 + printf 重定向到串口
  *          接线：PB6 -> USB-TTL 的 RXD，PB7 -> USB-TTL 的 TXD，GND 共地
  *          参数：115200 8N1，无流控
  ******************************************************************************
  */

#include "usart.h"

UART_HandleTypeDef huart1;

/**
  * @brief USART1 初始化：PA9/PA10 复用推挽，115200 8N1
  */
void MX_USART1_UART_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_AFIO_CLK_ENABLE();

  /* USART1 重映射：PB6 = TX，PB7 = RX（PA9/PA10 那两个孔不通，才改走这里） */
  __HAL_AFIO_REMAP_USART1_ENABLE();

  GPIO_InitStruct.Pin       = GPIO_PIN_6 | GPIO_PIN_7;
  GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  huart1.Instance          = USART1;
  huart1.Init.BaudRate     = 115200;
  huart1.Init.WordLength   = UART_WORDLENGTH_8B;
  huart1.Init.StopBits     = UART_STOPBITS_1;
  huart1.Init.Parity       = UART_PARITY_NONE;
  huart1.Init.Mode         = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;

  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief 把 newlib 的 _write 重定向到 USART1
  *        这样 printf / puts 的内容会直接从串口发出去
  *        链接时用的是 nosys.specs 里的弱符号版本，这里提供强符号覆盖它
  */
int _write(int file, char *ptr, int len)
{
  (void)file;
  HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
  return len;
}