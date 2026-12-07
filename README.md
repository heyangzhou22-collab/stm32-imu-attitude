# STM32 IMU 采集与姿态解算

用一块 STM32F103C8T6 最小系统板 + MPU6050，从空工程做到六轴采集、姿态解算、毫秒级时间同步全部实测闭环。

面向视觉/惯导紧耦合定位（VIO）里的 IMU 半边：先把"知道每一帧数据是什么时刻采的"这件事做扎实，再谈融合。

**限制条件**：没有示波器、没有相机、没有焊接设备，排针未焊。

**结果**：六个里程碑全部有原始日志支撑，无一项停留在"编译通过"。

| 指标 | 数值 |
|---|---|
| 动态 pitch 摆幅 | 42.5°（11.2 s 内 9 个周期，≈0.71 Hz） |
| 静止 roll / pitch 标准差 | 0.01° |
| 时间同步周期一致性 | 1 ms |
| 定时器实测误差 | 999.9877 Hz，−12 ppm（600 s 外部参考） |

---

## 一、六个里程碑

| 里程碑 | 实现要点 | 实测证据 |
|---|---|---|
| **M1 点灯** | 用户灯不在 PC13。用"分组闪 N 下"扫全场定位到 **PA8，高电平点亮** | 0.5 s 心跳肉眼可见；`GPIOA_ODR` 第 8 位在 0x0000/0x0100 间翻转 |
| **M2 串口** | A9/B7 是死孔，USART1 重映射到 **PB6=TX** | 115200-8-N-1，100 行/秒、5.2 KB/s，零丢字节 |
| **M3 定时器** | TIM2，PSC=71 / ARR=999 → 1 kHz 中断 | **999.9877 Hz，−12 ppm**（PC 墙钟 600 s / 60 锚点最小二乘） |
| **M4 六轴** | 硬件 I2C 孔位失效，改软件 bit-bang（**PB8=SCL / PB11=SDA**，≈200 kHz） | WHO_AM_I=0x68，100 Hz 连续采样不掉帧 |
| **M5 姿态** | 一阶互补滤波 α=0.98；陀螺零偏校准窗 1 s→5.5 s（前 50 帧丢弃） | 静止 σ 0.01°，yaw −0.002 °/s；动态跟手无延迟感 |
| **M6 同步** | 无相机：PA8 每 10 s 长亮 3 s + 串口打 `SYNC n t=<ms>`，用手机视频的自动曝光响应反推时间轴 | 两段恰好 3.00 s 的暗段、间隔 10.000 s，两次反算起点差 **1 ms** |

最终固件 27688 B Flash（42.3%）/ 2552 B RAM（12.5%）。

姿态实测（M5 互补滤波输出，10 Hz）：

![静态 20 s](docs/figures/fig_static_20s.png)

*静止、板子放平 20 s：roll −176.15°±0.01°、pitch 4.58°±0.01°、yaw 漂移 −0.02°/s*

![动态全段](docs/figures/fig_dynamic.png)

*手摆动态全段 27.4 s：前 16 s 静止，之后开始摆动*

![动态动作段](docs/figures/fig_dynamic_motion.png)

*动作段放大 12.3 s：pitch 在 −20.6° ~ +23.0° 之间连续 9 个周期，roll 同步小幅跟随*

---

## 二、三个真正花时间的地方

### 1. 排针没焊，用寄存器电测找出四个死孔

杜邦线插上去接触随机，先得知道哪些孔根本不通。

做法：用 ST-Link 的 `-w32` 把整组引脚改成输入上拉，再 `-r32` 读 `GPIOx_IDR`——读到 1 的针就是被外部上拉的针。再用 CH340 的 Break（拉低 TXD）与空闲高交替，判断某针是否真的跟着 TXD 走。

**结论：A9、B7、B9、B10 恒不通；PB6、PB8、PB11 可靠。** 整个接线方案就是被这四个死孔逼出来的（串口重映射、I2C 改软件模拟）。

![右边缘孔位](docs/hardware/right_edge.jpg)

*板子右边缘：排针一颗没焊，杜邦线只能靠针身顶住孔壁，这是接触随机的主因*

![左边缘孔位](docs/hardware/left_edge.jpg)

*板子左边缘：A9/B7 这一排正是死孔所在*

![CH340 模块](docs/hardware/ch340.jpg)

*CH340 模块：用 Break（拉低 TXD）与空闲高交替，判断某针是否真的跟着 TXD 走*

> 铁律：`-w32` 的十六进制必须带 `0x` 前缀，否则按十进制解析（`44444444` 会被当成 `0x02A62B1C`，把 CRL/CRH 写坏）。

### 2. 芯片会死锁，而且"读到 ID"不等于"芯片活着"

大幅晃动会让 MPU6050 内部死锁，复位主控无效，只有拔 VCC 断真电 3 秒才能活。

试过两条路，**都失败**：
- 9 个 SCL 时钟的总线恢复：180 s 内 90 次重试，**0 次成功**。因为这是"芯片内部死锁"，不是"从机把 SDA 拉死"。
- GPIO(PA10) 给模块供电：GPIO 只有 8 mA，带 LDO 压降约 1 V，模块欠压复位循环，串口全是 0。

顺带挖出一个更危险的隐患：**WHO_AM_I 出厂默认值本身就是 0x68**，欠压时初始化竟然能"通过"，然后读到一串 0。判据已改成写后回读三个非默认寄存器（PWR_MGMT_1 / SMPLRT_DIV / GYRO_CONFIG）。

### 3. 没有相机，怎么做出毫秒级时间同步

前三轮视频全废，因为一直在直接找 LED 光斑。

真正管用的是反着看：**LED 一亮，手机 AE 收紧，整个画面反而变暗**。抓住这个"反向方波"，并且只统计板子固定小 ROI 的亮度，信噪比才够。

v5 那条拍成功了：两段暗段恰好 3.00 s、间隔 10.000 s，两次反算的视频起点只差 1 ms。

![LED 标记对齐](docs/figures/fig_sync_align.png)

*视频亮度曲线（LED 亮时手机 AE 收紧、画面反而变暗）与串口 `SYNC` 时间戳落在同一时间轴；两段亮段各 3.00 s、间隔 10.000 s，反算视频起点偏差 1 ms*

![运动相关对齐](docs/figures/fig_sync_motion.png)

*大幅摆动段换用运动相关法：视频帧间运动能量与陀螺模长在同一时间轴上，相关扫描峰位 327.70 s（0.55），峰两侧 ±1 s 掉到 0.16 以下*

---

## 三、定时器精度：先怀疑尺子，再怀疑时钟

固件里那行 `[TIM2 1005 Hz]` 一度看起来像 0.5% 的时钟偏差。实际是**测量伪影**：代码逻辑是"累计 ≥1000 才打印，然后报差值"，所以这个数结构上永远 ≥1000，多出来的正是 10 ms 轮询的平均越冲量。

证据：v6 日志 239 个读数，最小值恰好 1000，一次没低过；分布集中在 1002–1009，均值 1005.5 = 1000 + 5.5。

给 MCU 找外部参考的办法：采集脚本把每次 `SYNC n t=` 的**到达 PC 时刻**也记下来，拉长到 600 秒，用 60 个锚点做最小二乘。自己的计数器和 SysTick 同源，互相比较永远是 1.000，**只有 PC 墙钟能当尺子**。

| 指标 | 结果 |
|---|---|
| 实测频率 | 999.9877 Hz |
| 相对误差 | −0.0012%（−12 ppm） |
| 端点法交叉核对 | 999.9932 Hz（−7 ppm） |
| 590 s 累计偏差 | −7.3 ms |
| 每小时 / 每天 | −0.04 s / −1.1 s |

![定时器时钟误差](docs/figures/fig_clock_600s.png)

*上：每 10 s 区间的实测频率（60 个锚点）；下：累计时间偏差 590 s 内 −7.3 ms，斜率 −12 ppm*

−12 ppm 落在普通无源晶振的正常范围里。**0.1% 的目标本来就达标，不用改 PSC、不用换晶振。**

---

## 四、三条排除掉的路（负结果也是结论）

| 路线 | 结论 | 原因 |
|---|---|---|
| SCL 时钟总线恢复 | 无效 | 芯片内部死锁，不是总线被拉死 |
| GPIO 给模块供电 | 无效 | 8 mA 带不动 LDO，欠压复位循环 |
| 大幅摆动下的软同步 | 不可用 | LED 标记被自动曝光与手持遮挡淹没（亮暗差仅 +1%）；运动相关法主峰 0.550 与次峰 0.543 并列，唯一性不成立 |

---

## 五、目录结构

```
firmware/06_M6/      最终版完整源码（Core/Inc、Core/Src、Makefile、链接脚本、release hex）
milestones/          M1–M5 各阶段源码快照，每份可独立编译
tools/               数据分析脚本（时钟校准、视频对齐、姿态仿真）
docs/figures/        成果图
docs/hardware/       硬件与飞线现场照片
data/samples/        原始日志与 CSV 样例
```

## 六、编译与烧录

### 环境

只需要 `arm-none-eabi-gcc` 13.x（[ARM 官方工具链](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)，或直接用 STM32CubeIDE 自带的那份）。不需要 CubeIDE 工程文件，Makefile 直接调编译器。

Makefile 默认从 PATH 找 `arm-none-eabi-gcc`；如果没加 PATH，用 `TOOLCHAIN_BIN` 指向工具链的 `bin` 目录即可：

```bat
:: Windows CMD，路径换成自己机器上的
set TOOLCHAIN_BIN=D:\STM32\CubeIDE\plugins\...\tools\bin
```

### 编译

```bash
cd firmware/06_M6
make -j4
```

产物在 `build/`：`LED_Blink.elf` / `.hex` / `.bin`，链接结束会打印内存占用（实测 **FLASH 27688 B / RAM 2552 B**）。

```bash
make clean        # 删除 build/
```

**可复现性**：本仓库源码 + 本 Makefile 编出的 hex 与归档的 `firmware/06_M6/LED_Blink_M6.hex` **逐字节一致**，MD5 均为 `6C04AAC6F3F86CA9715531364CA77824`（77953 B）。

> 已知坑：Windows 用户名含中文时，链接会报 `Cannot create temporary file in C:\Users\...\Temp`（gbk 路径传进 gcc 变乱码）。把 TMP 指到纯英文目录即可：
> ```bat
> set TMP=D:\tmp
> set TEMP=D:\tmp
> ```

### 烧录

ST-Link + STM32CubeProgrammer CLI：

```bash
STM32_Programmer_CLI -c port=SWD -w firmware/06_M6/LED_Blink_M6.hex -v -rst
```

或者用 CubeProgrammer 图形界面直接加载这个 hex。**只想跑起来看现象的话，用归档 hex 就行，不用配编译环境。**

## 七、已知限制

- **排针未焊**：靠针身顶住孔壁，晃动时仍会瞬时掉线（已复现 2 次）。计划热熔胶点固或换 XH2.54 端子线。
- **软同步有边界**：只在"机位固定、不遮挡、小幅度"时成立；大动作下 LED 会被 AE 和遮挡淹没。
- **Yaw 无磁力计**：绝对姿态必然漂，只能靠开机校准压制（−0.002 °/s）。
- **PA10 供电代码**：作为失败记录保留在固件里，实际不启用。

## 八、可复算性

表里每个数字都能用 `tools/` 下的脚本从 `data/samples/` 的原始日志重算：

- 时钟误差：`python tools/clock_check.py data/samples/sync_pc_arrival.csv`
- 视频对齐：`tools/align_prep.py` + `tools/draw_align.py`
- 姿态：`tools/attitude_sim.py`（离线参数扫描）

---

硬件：正点原子 M48Z-M3（STM32F103C8T6，64KB Flash / 20KB RAM）、MPU6050、ST-Link V2、CH340。
工具链：STM32CubeIDE 1.18.0 + arm-none-eabi-gcc，手写 Makefile（ST 在线器件库下线，改用离线手工组装 HAL 工程）。

## 相关仓库

- [sky130-eda-portfolio](https://github.com/heyangzhou22-collab/sky130-eda-portfolio) — 同一套"自己动手把东西做出来"的思路的数字侧：用 OpenLane + sky130 从 Verilog 做到 GDS，含时序收敛实验与门级仿真

## 许可

MIT License，见 [`LICENSE`](LICENSE)。代码类项目用 MIT 最常见；STM32 HAL 与 CubeIDE 生成的启动文件版权归 ST，随本项目一并分发。

