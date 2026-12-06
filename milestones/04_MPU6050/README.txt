LED_Blink —— M1 点灯 + M2 串口 + M3 定时器（STM32F103C8T6）
============================================

【硬件】
- 芯片：STM32F103C8T6（Cortex-M3，64KB Flash / 20KB RAM，LQFP48）
- 板子：蓝色最小系统板（Blue Pill 类），板载 8MHz 晶振、PC13 蓝色 LED（低电平点亮）
- 下载：4 针 SWD（3.3V / GND / SWDIO(DIO) / SWCLK(CLK)），需要 ST-Link
- 串口：USART1，PA9 = TX，PA10 = RX，接 USB-TTL 时 TX 对 RX 交叉、GND 共地
        （USB-TTL 一定选 3.3V 电平，不要 5V）

【程序做什么】
1. HAL_Init → 时钟配置（HSE 8MHz 经 PLL×9 = 72MHz；晶振不起振自动退回 HSI 64MHz）
2. GPIO：PC13 推挽输出；USART1：115200 8N1；TIM2：1kHz 更新中断
3. printf 通过 _write 重定向到 USART1，开机先打版本信息，之后每秒打印实测定时器频率
4. 中断里只做 g_tim2_ticks++；主循环每 500 个数翻转 PC13、每 1000 个数打印一次
现象：蓝灯 0.5s 闪一次；串口助手（115200-8-N-1）看到
      === STM32F103C8T6 boot ok ===
      SYSCLK = 72000000 Hz
      TIM2 1kHz started, checking...
      t = 1 s   TIM2 measured = 1000 Hz
      t = 2 s   TIM2 measured = 1000 Hz ...

【TIM2 时钟怎么算的】
HSE 8MHz → PLL×9 → SYSCLK 72MHz → AHB 不分频 72MHz → APB1 二分频 36MHz
APB1 分频≠1 时定时器时钟翻倍 → TIM2 时钟 = 72MHz
PSC = 72-1 → 计数频率 1MHz（1us 加一）；ARR = 1000-1 → 1ms 溢出 = 1kHz

【目录结构】
Core/Inc, Core/Src     用户代码（main.c / main.h / usart.c / usart.h / 中断 / MSP / HAL 配置头）
Drivers/CMSIS         CMSIS 内核头 + STM32F1 器件头 + startup_stm32f103xb.s 启动文件
Drivers/STM32F1xx_HAL_Driver   ST 官方 HAL 库源码
STM32F103C8TX_FLASH.ld 链接脚本（64KB Flash / 20KB RAM）
Makefile              构建脚本
build.bat / flash.bat 一键编译 / 一键烧录
build/                编译产物（LED_Blink.elf / .hex / .bin / .map）

【怎么编译】
方式一（推荐，最省事）：双击 build.bat
方式二（在 CubeIDE 里）：打开 STM32CubeIDE → Project Explorer 里选中工程 → Ctrl+B
        若提示 "make not found"，重启一次电脑（工具链路径已写进用户 PATH）

【怎么烧录】
1. ST-Link 的 4 根线接到板子 4 针 SWD 排针（丝印：3.3V、GND、DIO、CLK）
2. 双击 flash.bat（STM32_Programmer_CLI，SWD 模式写入并复位）
3. 也可以把 build\LED_Blink.hex 拖进 STM32CubeProgrammer 图形界面烧

【资源占用（M3 版本）】
FLASH 10408 B / 64 KB（15.9%）
RAM   2160 B / 20 KB（10.6%）
（M1 点灯版 3480 B/1584 B 见 02_工程\01_LED；M2 串口版 8964 B/2080 B 见 02_工程\02_UART）

【下一步 M4：I2C 读 MPU6050】
硬件 I2C1（PB6=SCL、PB7=SDA，模块 VCC 接 3.3V），HAL_I2C_Mem_Read 读
0x3B 起 14 字节：AX/AY/AZ + 温度 + GX/GY/GZ，除以 16384（±2g）和 131（±250°/s）换成物理量，
串口按 100Hz 打印。先读 WHO_AM_I(0x75) 确认为 0x68，再读数据。