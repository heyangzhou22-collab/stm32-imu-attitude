/**
  ******************************************************************************
  * @file    softi2c.h
  * @brief   Software (bit-bang) I2C master on PB8 (SCL) / PB11 (SDA)
  *
  *          Both pins are open-drain, relying on the 4.7k pull-ups that are
  *          already on the GY-521 module. About 200kHz.
  *
  *          All functions return 0 on success, 1 on NACK / bus stuck.
  ******************************************************************************
  */

#ifndef __SOFTI2C_H
#define __SOFTI2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

void    SoftI2C_Init(void);
uint8_t SoftI2C_BusRecover(void);
uint8_t SoftI2C_Probe(uint8_t dev7);
uint8_t SoftI2C_Write(uint8_t dev7, uint8_t reg, const uint8_t *buf, uint16_t len);
uint8_t SoftI2C_Read(uint8_t dev7, uint8_t reg, uint8_t *buf, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __SOFTI2C_H */