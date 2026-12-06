/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.h
  * @brief   LED_Blink project header (STM32F103C8T6, M48Z-M3 board)
  *          User LED is on PA8 and is ACTIVE HIGH (pin high = lit).
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* Onboard user LED of M48Z-M3: PA8, active high */
#define LED_Pin        GPIO_PIN_8
#define LED_GPIO_Port  GPIOA
#define LED_ON_LEVEL   GPIO_PIN_SET
#define LED_OFF_LEVEL  GPIO_PIN_RESET

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
