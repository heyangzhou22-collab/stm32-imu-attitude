LED_Blink —— M1 点灯 + M2 串口（STM32F103C8T6）
============================================

【硬件】
- 芯片：STM32F103C8T6（Cortex-M3，64KB Flash / 20KB RAM，LQFP48）
- 板子：蓝色最小系统板（Blue Pill 类），板载 8MHz 晶振、PC13 蓝色 LED（低电平点亮）
- 下载：4 针 SWD（3.3V / GND / SWDIO(DIO) / SWCLK(CLK)），需要 ST-Link
- 串口：USART1，PA9 = TX，PA10 = RX，接 USB-TTL 时 TX 对 RX 交叉、GND 共地
        （USB-TTL 一定选 3.3V 电平，不要 5V）

【程序做什么】
1. HAL_Init → 时钟配置（HSE 8MHz 经 PLL×9 = 72MHz；晶振不起振自动退回 HSI 64MHz）
2. GPIO：PC13 推挽输出；USART1：115200 8N1
3. printf 通过 _write 重定向到 USART1，开机先打一行版本信息，然后每秒打印 t = N s
4. 主循环里每 500ms 翻转 PC13
现象：蓝灯 0.5s 闪一次；串口助手（115200-8-N-1）看到
      === STM32F103C8T6 boot ok ===
      SYSCLK = 72000000 Hz
      start counting...
      t = 1 s
      t = 2 s ...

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

【资源占用（M2 版本）】
FLASH 8964 B / 64 KB（13.7%）
RAM   2080 B / 20 KB（10.2%）
（只有点灯的 M1 版本：FLASH 3480 B / RAM 1584 B，归档在 D:\STM32\02_工程\01_LED）

【下一步 M3 定时器】
用 TIM2 做 1kHz 中断（72MHz / 72 / 1000），在中断里累加计数器，
主循环每秒把计数差打出来验证频率；顺便理解 HAL_TIM_Base_Init + NVIC。