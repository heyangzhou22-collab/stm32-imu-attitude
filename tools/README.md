# tools — 数据分析脚本

全部为 Python 3 / PowerShell，只依赖 numpy、matplotlib、opencv-python，无私有库。

## 时钟精度

| 脚本 | 用途 |
|---|---|
| `clock_check.py` | 读采集时生成的 `_sync.csv`（每行 `SYNC n t=ms` + PC 到达时刻），最小二乘拟合实测频率、相对误差、累计偏差 |
| `v6_anchors.py` | 从 v6 日志里提取 SYNC 锚点，生成 `_sync.csv` |
| `draw_clock.py` | 画「每 10 s 区间实测频率 + 累计偏差」双图（对应 `docs/figures/fig_clock_600s.png`） |

用法：

```bash
python tools/clock_check.py data/samples/sync_pc_arrival.csv
```

## 视频时间对齐（M6）

| 脚本 | 用途 |
|---|---|
| `align_prep.py` | 读视频，统计固定 ROI 的平均亮度序列，输出亮度 CSV |
| `draw_align.py` | 在亮度曲线上标出下降沿/上升沿，反算视频起点，画对齐图 |

思路：LED 长亮时手机 AE 收紧、画面整体变暗，形成「反向方波」。只统计板子附近的固定小 ROI，避开背景干扰。

## 姿态

| 脚本 | 用途 |
|---|---|
| `attitude_sim.py` | 离线仿真：用「真实角速度 + 零偏 + 噪声」造 MPU6050 数据，跑同一套互补滤波公式，扫描 α 从 0.95 到 0.999，验证 0.98 是折中点 |

## 采集

| 脚本 | 用途 |
|---|---|
| `capture_serial.ps1` | PowerShell 串口采集，按行落盘，可选同时记录 PC 到达时刻（时钟校准用） |
