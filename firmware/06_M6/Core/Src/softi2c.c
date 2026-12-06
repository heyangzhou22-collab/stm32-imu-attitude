/**
  ******************************************************************************
  * @file    softi2c.c
  * @brief   Software (bit-bang) I2C master
  *
  *          Wiring used by this project:
  *            SCL -> PB8
  *            SDA -> PB11
  *          Both are GPIO open-drain outputs. Writing 1 releases the line
  *          (the external 4.7k pull-up on the module raises it), writing 0
  *          pulls it low. Reading GPIOB->IDR gives the real bus level.
  ******************************************************************************
  */

#include "softi2c.h"

#define SCL_PIN   GPIO_PIN_8
#define SDA_PIN   GPIO_PIN_11
#define I2C_PORT  GPIOB

/* ~2us half period at 72MHz -> about 200kHz */
static inline void i2c_delay(void)
{
  for (volatile uint32_t i = 0; i < 36U; i++)
  {
    __NOP();
  }
}

static inline void scl_high(void) { I2C_PORT->BSRR = SCL_PIN; i2c_delay(); }
static inline void scl_low(void)  { I2C_PORT->BRR  = SCL_PIN; i2c_delay(); }
static inline void sda_high(void) { I2C_PORT->BSRR = SDA_PIN; i2c_delay(); }
static inline void sda_low(void)  { I2C_PORT->BRR  = SDA_PIN; i2c_delay(); }
static inline uint8_t sda_read(void) { return (I2C_PORT->IDR & SDA_PIN) ? 1U : 0U; }

/**
  * @brief Configure PB8 / PB11 as open-drain outputs, bus idle
  */
void SoftI2C_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOB_CLK_ENABLE();

  gpio.Pin   = SCL_PIN | SDA_PIN;
  gpio.Mode  = GPIO_MODE_OUTPUT_OD;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(I2C_PORT, &gpio);

  I2C_PORT->BSRR = SCL_PIN | SDA_PIN;
  i2c_delay();
}

static void i2c_stop(void);

/**
  * @brief Bus recovery: free a slave that is holding SDA low.
  *
  *        A byte interrupted by a yanked wire leaves the slave mid-transfer,
  *        driving SDA down forever and ignoring every later start. Clocking
  *        SCL up to 9 times lets it finish the byte and release SDA; a STOP
  *        then puts the bus back to idle.
  *
  * @retval 0 bus idle / recovered, 1 SDA still stuck low
  */
uint8_t SoftI2C_BusRecover(void)
{
  uint8_t i;

  sda_high();                 /* release SDA, let the pull-up do the work */

  for (i = 0U; i < 9U; i++)
  {
    if (sda_read()) { break; }  /* slave already let go */
    scl_high();
    scl_low();
  }

  i2c_stop();                 /* SDA low -> SCL high -> SDA high */

  return sda_read() ? 0U : 1U;
}

static void i2c_start(void)
{
  sda_high();
  scl_high();
  sda_low();
  scl_low();
}

static void i2c_stop(void)
{
  sda_low();
  scl_high();
  sda_high();
}

/* returns 0 = ACK received, 1 = NACK */
static uint8_t i2c_write_byte(uint8_t b)
{
  uint8_t i, nack;

  for (i = 0; i < 8U; i++)
  {
    if (b & 0x80U) { sda_high(); } else { sda_low(); }
    b <<= 1;
    scl_high();
    scl_low();
  }

  sda_high();            /* release SDA so the slave can pull it down */
  scl_high();
  nack = sda_read();     /* 0 means the slave acknowledged */
  scl_low();

  return nack;
}

/* ack = 1 -> send ACK, ack = 0 -> send NACK */
static uint8_t i2c_read_byte(uint8_t ack)
{
  uint8_t i, b = 0;

  sda_high();
  for (i = 0; i < 8U; i++)
  {
    scl_high();
    b <<= 1;
    if (sda_read()) { b |= 1U; }
    scl_low();
  }

  if (ack) { sda_low(); } else { sda_high(); }
  scl_high();
  scl_low();
  sda_high();

  return b;
}

/**
  * @brief Probe: address only, no data
  */
uint8_t SoftI2C_Probe(uint8_t dev7)
{
  uint8_t nack;

  i2c_start();
  nack = i2c_write_byte((uint8_t)(dev7 << 1));
  i2c_stop();

  return nack;
}

/**
  * @brief Write len bytes starting at register 'reg'
  */
uint8_t SoftI2C_Write(uint8_t dev7, uint8_t reg, const uint8_t *buf, uint16_t len)
{
  uint16_t i;

  i2c_start();
  if (i2c_write_byte((uint8_t)(dev7 << 1)) != 0U) { i2c_stop(); return 1; }
  if (i2c_write_byte(reg) != 0U)                  { i2c_stop(); return 1; }

  for (i = 0; i < len; i++)
  {
    if (i2c_write_byte(buf[i]) != 0U) { i2c_stop(); return 1; }
  }

  i2c_stop();
  return 0;
}

/**
  * @brief Read len bytes starting at register 'reg' (repeated start)
  */
uint8_t SoftI2C_Read(uint8_t dev7, uint8_t reg, uint8_t *buf, uint16_t len)
{
  uint16_t i;

  if (len == 0U) { return 0; }

  i2c_start();
  if (i2c_write_byte((uint8_t)(dev7 << 1)) != 0U) { i2c_stop(); return 1; }
  if (i2c_write_byte(reg) != 0U)                  { i2c_stop(); return 1; }

  i2c_start();  /* repeated start */
  if (i2c_write_byte((uint8_t)((dev7 << 1) | 1U)) != 0U) { i2c_stop(); return 1; }

  for (i = 0; i < len; i++)
  {
    buf[i] = i2c_read_byte((uint8_t)(i < (len - 1U)));   /* NACK on last byte */
  }

  i2c_stop();
  return 0;
}