/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   M1+M2+M3+M4+M5：LED + 串口 + 1kHz 时基 + MPU6050 六轴采集 + 互补滤波姿态
  *          芯片：STM32F103C8T6（Cortex-M3, 64KB Flash, 20KB RAM, LQFP48）
  *          晶振：板载 8MHz 无源晶振，PLL x9 -> 72MHz
  *
  *          现象：
  *            PA8 用户 LED 心跳：每 1 秒亮 50ms 短闪（活着）；同步标记（M6 软同步）：每 10 秒亮 1000ms 长亮并串口打印 SYNC 行
  *            USART1 115200 输出：
  *              开机打印版本号和 WHO_AM_I
  *              找到传感器后，每 10ms（100Hz）打印一行原始六轴数据
  *              每秒打印一行：1 秒采了多少帧 + 换算后的 g / °/s / 温度
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "usart.h"
#include "tim.h"
#include "i2c.h"
#include "softi2c.h"
#include "mpu6050.h"
#include "attitude.h"
#include <stdio.h>

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MPU6050_CalibGyro(void);

/* ---- 传感器电源开关 ----
 * GY-521 的 VCC 不接 3V3，改接 PA10，由 GPIO 直接供电（模块约 6mA，GPIO 8mA 以内够用）。
 * MPU6050 一旦在传输中途被打断，会挂在"不应答任何地址"的状态，此时打 9 个 SCL 时钟
 * 也救不回来（实测 180 秒 / 约 90 次重试全部无效），只有真正掉电重启才能清掉。
 * 所以这里让固件自己当电源开关：重试三次不应答，就断电 200ms 再上电。 */
#define MPU_PWR_PIN   GPIO_PIN_10
#define MPU_PWR_PORT  GPIOA

static void MPU_PowerInit(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin   = MPU_PWR_PIN;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(MPU_PWR_PORT, &gpio);

  HAL_GPIO_WritePin(MPU_PWR_PORT, MPU_PWR_PIN, GPIO_PIN_SET);
}

static void MPU_PowerCycle(void)
{
  /* 断电前先把 I2C 两条线拉低，免得 3.3V 经 SCL/SDA 倒灌进没电的模块 */
  GPIOB->BRR = GPIO_PIN_8 | GPIO_PIN_11;

  HAL_GPIO_WritePin(MPU_PWR_PORT, MPU_PWR_PIN, GPIO_PIN_RESET);
  HAL_Delay(200);
  HAL_GPIO_WritePin(MPU_PWR_PORT, MPU_PWR_PIN, GPIO_PIN_SET);
  HAL_Delay(150);            /* 等模块内部 LDO 起来 + 上电复位完成 */
}

/* ---- M6 软同步：LED 打点 + 串口 SYNC ----
 * 手机没有快门线，无法外部触发，所以靠"视频里看得见的光"对时间轴：
 *   心跳 = 每 1 秒亮 50ms 的超短闪，表示程序在跑
 *   同步 = 每 10 秒亮 1000ms 的长亮，同时串口打印一行 "SYNC n t=<ms>"
 * 后期在视频里找到那次长亮，对应 SYNC 行的 t 值，就得到视频与数据的时间偏移。 */
#define BEAT_PERIOD_MS   1000U    /* 心跳周期 1s */
#define BEAT_ON_MS         50U    /* 心跳亮 50ms */
#define SYNC_PERIOD_MS  10000U    /* 同步标记周期 10s */
#define SYNC_ON_MS       3000U    /* 同步标记长亮 3s（对抗手机自动曝光，短闪会被抹掉） */

int main(void)
{
  uint32_t tick_led     = 0;   /* LED 时基（当前这一次亮/灭的起点） */
  uint32_t tick_beat    = 0;   /* 心跳计时起点 */
  uint32_t tick_sync    = 0;   /* 同步标记计时起点 */
  uint8_t  led_state    = 0;   /* 0=灭 1=心跳短亮 2=同步长亮 */
  uint32_t sync_idx     = 0;   /* 同步标记序号 */
  uint32_t tick_sample  = 0;   /* 采样时基 */
  uint32_t tick_stat    = 0;   /* 每秒统计时基 */
  uint32_t tick_retry   = 0;   /* 传感器掉线重试时基 */
  uint32_t samples      = 0;   /* 累计成功采样帧数 */
  uint32_t samples_prev = 0;   /* 上一秒的帧数，用来算实际速率 */
  uint32_t tick_prev    = 0;   /* 上一秒的 TIM2 计数，用来算实测频率 */
  uint8_t  mpu_ok       = 0;
  uint8_t  fail_cnt     = 0;   /* 连续重试失败次数，满 3 次断电重启传感器 */
  uint8_t  ret;

  int16_t acc[3]  = {0};
  int16_t gyro[3] = {0};
  int16_t temp    = 0;

  /* 复位所有外设，初始化 Flash 接口和 SysTick */
  HAL_Init();

  /* 系统时钟配置：72MHz */
  SystemClock_Config();

  /* 外设初始化 */
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_TIM2_Init();
  /* MX_I2C1_Init();  已停用：传感器改走软件 I2C（PB8=SCL, PB11=SDA），见 softi2c.c */
  MPU_PowerInit();          /* PA10 给传感器供电，先上电再做 I2C */
  HAL_Delay(150);
  SoftI2C_Init();

  /* printf 不缓冲，保证立刻发出去 */
  setvbuf(stdout, NULL, _IONBF, 0);

  printf("\r\n=== STM32F103C8T6 boot ok (M4: MPU6050) ===\r\n");
  printf("SYSCLK = %lu Hz\r\n", (unsigned long)HAL_RCC_GetSysClockFreq());

  /* 探测 MPU6050：失败也不死等，主循环里每 2 秒重试一次 */
  Attitude_Init();
  ret = MPU6050_Init();
  if (ret == MPU6050_OK)
  {
    mpu_ok = 1;
    printf("MPU6050 OK, WHO_AM_I = 0x%02X\r\n", MPU6050_WhoAmI());
    MPU6050_CalibGyro();          /* 静止校准陀螺零偏，别摇晃板子 */
    printf("start sampling at 100 Hz, attitude ready ...\r\n");
  }
  else if (ret == MPU6050_ERR_WHOAMI)
  {
    printf("MPU6050 ID mismatch (0x%02X), expected 0x68\r\n", MPU6050_WhoAmI());
  }
  else if (ret == MPU6050_ERR_VERIFY)
  {
    /* ID 读到 0x68 但寄存器写不进去：这是欠压或芯片挂死，不是接线问题 */
    printf("MPU6050 ID=0x68 but reg 0x%02X won't hold - undervolt / chip hung\r\n",
           MPU6050_LastBadReg());
  }
  else
  {
    printf("MPU6050 NOT FOUND - check VCC(3V3) GND SCL(PB8) SDA(PB11)\r\n");
  }

  while (1)
  {
    /* ---- 1. LED：心跳短闪（50ms/1s）+ 同步标记长亮（1000ms/10s）---- */
    if (led_state == 1U && (g_tim2_ticks - tick_led >= BEAT_ON_MS))
    {
      led_state = 0U;
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_OFF_LEVEL);
    }
    else if (led_state == 2U && (g_tim2_ticks - tick_led >= SYNC_ON_MS))
    {
      led_state = 0U;
      tick_beat = g_tim2_ticks;                    /* 长亮刚结束，重新起心跳计时 */
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_OFF_LEVEL);
    }
    else if (led_state == 0U)
    {
      if (g_tim2_ticks - tick_sync >= SYNC_PERIOD_MS)
      {
        /* 锚定在整 10s 网格上：tick_sync 只加周期，不取当前时刻，
         * 这样主循环打印造成的几毫秒延迟不会一次次累计，
         * 同步标记之间的间隔才是干净的 10000ms，可以拿来测时钟漂移 */
        tick_sync += SYNC_PERIOD_MS;
        if (g_tim2_ticks - tick_sync > SYNC_PERIOD_MS)
        {
          tick_sync = g_tim2_ticks;      /* 落后太多（比如刚断电重启）就重新对齐 */
        }
        tick_led  = g_tim2_ticks;
        led_state = 2U;
        HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_ON_LEVEL);
        printf("SYNC %lu t=%lu\r\n", (unsigned long)sync_idx, (unsigned long)g_tim2_ticks);
        sync_idx++;
      }
      else if (g_tim2_ticks - tick_beat >= BEAT_PERIOD_MS)
      {
        tick_beat = g_tim2_ticks;
        tick_led  = g_tim2_ticks;
        led_state = 1U;
        HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_ON_LEVEL);
      }
    }

    /* ---- 2. 传感器在线时：每 10ms 采一帧（100Hz）---- */
    if (mpu_ok && (g_tim2_ticks - tick_sample >= 10U))
    {
      tick_sample = g_tim2_ticks;

      if (MPU6050_ReadRaw(acc, gyro, &temp) == 0)
      {
        samples++;

        /* 原始值换算成物理量：加速度 /16384（±2g）、角速度 /65.5（±500°/s） */
        Attitude_Update(acc[0] / 16384.0f, acc[1] / 16384.0f, acc[2] / 16384.0f,
                        gyro[0] / 65.5f,  gyro[1] / 65.5f,  gyro[2] / 65.5f,
                        0.01f);

        printf("a=%6d,%6d,%6d  g=%6d,%6d,%6d\r\n",
               acc[0], acc[1], acc[2], gyro[0], gyro[1], gyro[2]);

        /* 姿态角每 100ms 输出一行（10Hz），不然 100Hz 太快看不清 */
        if ((samples % 10U) == 0U)
        {
          printf("  -> roll = %+7.2f  pitch = %+7.2f  yaw = %+7.2f\r\n",
                 Attitude_Roll(), Attitude_Pitch(), Attitude_Yaw());
        }
      }
      else
      {
        /* 读失败说明线松了或掉电，退回去重试 */
        printf("I2C read error, sensor lost\r\n");
        mpu_ok = 0;
        tick_retry = g_tim2_ticks;
      }
    }

    /* ---- 3. 传感器不在线：每 2 秒重试一次 ---- */
    if (!mpu_ok && (g_tim2_ticks - tick_retry >= 2000U))
    {
      tick_retry = g_tim2_ticks;
      if (MPU6050_Init() == MPU6050_OK)
      {
        mpu_ok = 1;
        fail_cnt = 0;
        samples_prev = samples;
        printf("MPU6050 OK now, WHO_AM_I = 0x%02X\r\n", MPU6050_WhoAmI());
      }
      else if (++fail_cnt >= 3U)
      {
        /* 三次都不应答：判定芯片挂死，硬断电一次再试 */
        fail_cnt = 0;
        printf("MPU6050 hung, power-cycling VCC(PA10) ...\r\n");
        MPU_PowerCycle();
        if (MPU6050_Init() == MPU6050_OK)
        {
          mpu_ok = 1;
          samples_prev = samples;
          printf("MPU6050 OK now after power cycle, WHO_AM_I = 0x%02X\r\n", MPU6050_WhoAmI());
        }
        else
        {
          printf("MPU6050 still dead after power cycle\r\n");
        }
      }
      else
      {
        printf("MPU6050 still not found ...\r\n");
      }
    }

    /* ---- 4. 每秒打印一次统计 ---- */
    if (g_tim2_ticks - tick_stat >= 1000U)
    {
      uint32_t now = g_tim2_ticks;

      tick_stat = now;

      printf("[TIM2 %lu Hz] frames/s = %lu",
             (unsigned long)(now - tick_prev),
             (unsigned long)(samples - samples_prev));
      tick_prev    = now;
      samples_prev = samples;

      if (mpu_ok)
      {
        printf("  | roll = %+7.2f  pitch = %+7.2f  yaw = %+7.2f",
               Attitude_Roll(), Attitude_Pitch(), Attitude_Yaw());
      }
      printf("\r\n");
    }
  }
}

/**
  * @brief 陀螺零偏校准：静止采 100 帧求平均，作为 0°/s 的参考
  *        校准期间板子必须静止放平，否则零偏会被"运动"污染，yaw 漂得更快
  */
static void MPU6050_CalibGyro(void)
{
  MPU6050_Data_t d;
  float    sx = 0.0f;
  float    sy = 0.0f;
  float    sz = 0.0f;
  uint16_t n  = 0;
  uint16_t i;

  printf("gyro calibrating 5s, keep the board still ...\r\n");

  for (i = 0; i < 550U; i++)      /* 550 x 10ms = 5.5s，前 50 帧丢弃（上电热稳定） */
  {
    if (MPU6050_ReadData(&d) == 0)
    {
      if (i >= 50U)
      {
        sx += d.gyro_x;
        sy += d.gyro_y;
        sz += d.gyro_z;
        n++;
      }
    }
    HAL_Delay(10);
  }

  if (n > 0U)
  {
    Attitude_SetGyroBias(sx / (float)n, sy / (float)n, sz / (float)n);
    printf("gyro bias = %+6.2f %+6.2f %+6.2f dps\r\n",
           sx / (float)n, sy / (float)n, sz / (float)n);
  }
  else
  {
    printf("gyro calibrate failed (no valid frame)\r\n");
  }
}

/**
  * @brief 系统时钟配置：HSE 8MHz -> PLL x9 = 72MHz
  *        如果外部晶振起振失败，自动退回 HSI 64MHz，保证程序仍能运行
  */
static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /* 打开 HSE 并配置 PLL */
  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState            = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL          = RCC_PLL_MUL9;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    /* 外部晶振不可用：改用内部 HSI/2 * 16 = 64MHz */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSI_DIV2;
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL16;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
      Error_Handler();
    }
  }

  /* AHB = 72MHz, APB1 = 36MHz, APB2 = 72MHz */
  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO 初始化：PA8 推挽输出（板载用户 LED，高电平点亮）
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 打开 GPIOA 时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* LED 默认关闭（PA8 输出低电平 = 灭） */
  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_OFF_LEVEL);

  GPIO_InitStruct.Pin   = LED_Pin;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_GPIO_Port, &GPIO_InitStruct);
}

/**
  * @brief 出错处理：关中断、LED 快速闪烁提示
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    for (volatile uint32_t i = 0; i < 400000; i++) { __NOP(); }
  }
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
}
#endif