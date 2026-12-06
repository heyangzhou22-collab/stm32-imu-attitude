# firmware / 06_M6 — 最终版固件

M1–M6 全部完成后的源码快照，对应板上实际运行的固件。

## 目录

```
Core/Inc/            头文件（main.h、mpu6050.h、softi2c.h、attitude.h、tim.h、usart.h）
Core/Src/            源文件
  main.c             主循环：100 Hz 采样、姿态更新、1 Hz 统计、10 s 一次 SYNC 标记
  softi2c.c          GPIO 模拟 I2C（PB8=SCL / PB11=SDA，开漏 + 外部 4.7k 上拉，约 200 kHz）
  mpu6050.c          MPU6050 初始化、零偏校准、14 字节突发读
  attitude.c         一阶互补滤波（α=0.98）
  tim.c              TIM2 1 kHz 时基（PSC=71 / ARR=999）
  usart.c            USART1 重映射到 PB6=TX（115200-8-N-1）
Drivers/             STM32F1 HAL 库与 CMSIS（编译必需）
Makefile             手写构建脚本
STM32F103C8TX_FLASH.ld  链接脚本（64KB Flash / 20KB RAM）
LED_Blink_M6.hex     可直接烧录的 release 固件
```

## 编译

需要 `arm-none-eabi-gcc`（13.x 验证通过）。Makefile 优先使用 CubeIDE 自带工具链，找不到则回退到 PATH。

```bash
make -j4
```

产物在 `build/`：`.elf` / `.hex` / `.bin`，同时打印内存占用。

**可复现性**：用本仓库源码 + 本 Makefile 编译出的 hex，与归档的 `LED_Blink_M6.hex` **逐字节一致**（MD5 `6C04AAC6F3F86CA9715531364CA77824`，77953 B）。说明归档固件与源码严格对应。

实测占用：**FLASH 27688 B（42.3%）/ RAM 2552 B（12.5%）**。

## 烧录

```bash
STM32_Programmer_CLI -c port=SWD -w LED_Blink_M6.hex -v -rst
```

或直接用 STM32CubeProgrammer 图形界面加载 hex。

## 注意

- 引脚分配是被硬件逼出来的：A9/B7/B9/B10 四个排针孔不通，所以 USART1 重映射到 PB6、I2C 改软件模拟走 PB8/PB11。
- `main.c` 里保留了一段 PA10 给传感器供电的代码，**实际不启用**——GPIO 只有 8 mA，带不动 LDO，会欠压复位循环。留作负结果记录。
- WHO_AM_I 判据已改为「写 PWR_MGMT_1 / SMPLRT_DIV / GYRO_CONFIG 后回读」，不再只看 ID（出厂默认就是 0x68，会假阳性）。
