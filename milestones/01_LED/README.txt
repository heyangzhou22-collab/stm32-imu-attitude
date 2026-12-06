LED_Blink —— 第一个工程（STM32F103C8T6）
============================================

【硬件】
- 芯片：STM32F103C8T6（Cortex-M3，64KB Flash / 20KB RAM，LQFP48）
- 板子：蓝色最小系统板（Blue Pill 类），板载 8MHz 晶振、PC13 蓝色 LED（低电平点亮）
- 下载：4 针 SWD（3.3V / GND / SWDIO(DIO) / SWCLK(CLK)），需要 ST-Link

【程序做什么】
HAL_Init → 时钟配置（HSE 8MHz 经 PLL×9 = 72MHz；晶振不起振会自动退回 HSI 64MHz）
→ GPIO 初始化（PC13 推挽输出）→ while(1) 里每 500ms 翻转一次 PC13
现象：板子上的蓝灯 0.5 秒亮、0.5 秒灭。

【目录结构】
Core/Inc, Core/Src     用户代码（main.c / main.h / 中断 / MSP / 时钟配置 / HAL 配置头）
Drivers/CMSIS         CMSIS 内核头 + STM32F1 器件头 + startup_stm32f103xb.s 启动文件
Drivers/STM32F1xx_HAL_Driver   ST 官方 HAL 库源码
STM32F103C8TX_FLASH.ld 链接脚本（64KB Flash / 20KB RAM）
Makefile              构建脚本
build.bat / flash.bat 一键编译 / 一键烧录
build/                编译产物（LED_Blink.elf / .hex / .bin / .map）

【怎么编译】
方式一（推荐，最省事）：双击 build.bat
方式二（在 CubeIDE 里）：打开 STM32CubeIDE → 左侧 Project Explorer 里选中 LED_Blink
        → 工具栏小锤子（Build）或 Ctrl+B。
        注意：IDE 需要能找到 make，用户 PATH 已加入 CubeIDE 自带的 make 与 GCC 目录，
        若还提示 "make not found"，重启一次电脑即可生效。

【怎么烧录】
1. ST-Link 的 4 根线接到板子的 4 针 SWD 排针（丝印对上：3.3V、GND、DIO、CLK）
2. 双击 flash.bat（内部调用 STM32_Programmer_CLI，SWD 模式写入并复位）
3. 也可以把 build\LED_Blink.hex 拖进 STM32CubeProgrammer 图形界面烧

【资源占用】
FLASH 3480 B / 64 KB（5.3%）
RAM   1584 B / 20 KB（7.7%）

【下一步可以试的】
- 改 HAL_Delay(500) 的数值，看闪烁快慢
- 加一个按键（PA0）做输入，用 HAL_GPIO_ReadPin 读取
- 打开串口 USART1（PA9/PA10）打印 "hello"，配合 printf 重定向