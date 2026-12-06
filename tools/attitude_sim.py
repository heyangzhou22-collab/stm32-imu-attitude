"""
M5 互补滤波离线验证脚本
------------------------------------------------------------
在 PC 上模拟 MPU6050 的输出（真实量 + 零偏 + 噪声），
把 attitude.c 里的公式原样搬成 Python，用来选参数、验证行为。

检查四件事：
  1. 静止放平 60s：roll/pitch 是否稳在 0 附近
  2. 陀螺有零偏时，校零前后 yaw 漂移差多少
  3. 突然倾斜 30deg：多久收敛到 1deg 以内（跟手性）
  4. 正弦摆动 ±20deg：动态跟踪误差（补滤对快动作必然有滞后）

运行： python attitude_sim.py
"""

import math
import random

DT = 0.01                 # 100Hz
RAD2DEG = 57.295779513

ACC_NOISE = 0.02          # g，约 2mg 抖动
GYRO_NOISE = 0.05         # deg/s
REAL_BIAS = (0.8, -0.5, 0.35)   # 陀螺真实零偏 deg/s（MPU6050 常见量级）

random.seed(2026)


class ComplementaryFilter:
    """与 Core/Src/attitude.c 中的 Attitude_Update 一一对应"""

    def __init__(self, alpha):
        self.alpha = alpha
        self.tau = DT * alpha / (1.0 - alpha)    # 等效时间常数，秒
        self.roll = 0.0
        self.pitch = 0.0
        self.yaw = 0.0
        self.bias = (0.0, 0.0, 0.0)
        self.inited = False

    def set_bias(self, bx, by, bz):
        self.bias = (bx, by, bz)

    def update(self, ax, ay, az, gx, gy, gz, dt=DT):
        roll_acc = math.atan2(ay, az) * RAD2DEG
        pitch_acc = math.atan2(-ax, math.sqrt(ay * ay + az * az)) * RAD2DEG

        if ax == 0.0 and ay == 0.0 and az == 0.0:
            roll_acc, pitch_acc = self.roll, self.pitch

        if not self.inited:
            self.roll, self.pitch, self.yaw = roll_acc, pitch_acc, 0.0
            self.inited = True
            return

        bx, by, bz = self.bias
        self.roll = self.alpha * (self.roll + (gx - bx) * dt) + (1 - self.alpha) * roll_acc
        self.pitch = self.alpha * (self.pitch + (gy - by) * dt) + (1 - self.alpha) * pitch_acc
        self.yaw += (gz - bz) * dt


def tilt_to_acc(roll_deg, pitch_deg):
    """由真实姿态反推理想加速度计读数（g）"""
    r = math.radians(roll_deg)
    p = math.radians(pitch_deg)
    return (-math.sin(p),
            math.sin(r) * math.cos(p),
            math.cos(r) * math.cos(p))


def nz(v, sigma):
    return v + random.gauss(0.0, sigma)


def sample(truth_roll, truth_pitch, rate_gx, rate_gy, rate_gz, bias=True):
    """模拟一帧：加速度计测重力投影，陀螺测角速度+零偏"""
    ax, ay, az = tilt_to_acc(truth_roll, truth_pitch)
    bx, by, bz = REAL_BIAS if bias else (0.0, 0.0, 0.0)
    return (nz(ax, ACC_NOISE), nz(ay, ACC_NOISE), nz(az, ACC_NOISE),
            nz(rate_gx + bx, GYRO_NOISE), nz(rate_gy + by, GYRO_NOISE),
            nz(rate_gz + bz, GYRO_NOISE))


def run_static(alpha, seconds=60.0, calibrated=True):
    f = ComplementaryFilter(alpha)
    if calibrated:
        f.set_bias(*REAL_BIAS)
    worst = 0.0
    for _ in range(int(seconds / DT)):
        f.update(*sample(0.0, 0.0, 0.0, 0.0, 0.0))
        worst = max(worst, abs(f.roll), abs(f.pitch))
    return worst, f.yaw


def run_step(alpha, target=30.0, seconds=5.0):
    f = ComplementaryFilter(alpha)
    f.set_bias(*REAL_BIAS)
    for _ in range(int(1.0 / DT)):        # 先在水平位置稳定 1s
        f.update(*sample(0.0, 0.0, 0.0, 0.0, 0.0))
    t_settle = None
    for i in range(int(seconds / DT)):
        f.update(*sample(0.0, target, 0.0, 0.0, 0.0))
        if t_settle is None and abs(f.pitch - target) < 1.0:
            t_settle = i * DT
    return (t_settle if t_settle is not None else float("nan")), abs(f.pitch - target)


def run_sine(alpha, freq, amp=20.0, seconds=10.0):
    f = ComplementaryFilter(alpha)
    f.set_bias(*REAL_BIAS)
    errs = []
    for i in range(int(seconds / DT)):
        t = i * DT
        truth = amp * math.sin(2 * math.pi * freq * t)
        rate = amp * 2 * math.pi * freq * math.cos(2 * math.pi * freq * t)
        f.update(*sample(0.0, truth, 0.0, rate, 0.0))
        if t > 2.0:              # 跳过起始过渡
            errs.append(abs(f.pitch - truth))
    rms = math.sqrt(sum(e * e for e in errs) / len(errs))
    return rms, max(errs)


def compare_alpha():
    print("alpha    tau(s)  静止最大偏差  阶跃收敛(s)  0.5Hz误差RMS  1Hz误差RMS")
    for alpha in (0.95, 0.98, 0.99, 0.995, 0.999):
        worst, _ = run_static(alpha)
        t_settle, _ = run_step(alpha)
        r05, _ = run_sine(alpha, 0.5)
        r10, _ = run_sine(alpha, 1.0)
        tau = DT * alpha / (1 - alpha)
        print("%.3f   %5.2f   %8.2fdeg   %8.2fs   %8.2fdeg   %8.2fdeg"
              % (alpha, tau, worst, t_settle, r05, r10))


if __name__ == "__main__":
    print("=== M5 互补滤波离线验证 (100Hz, 陀螺零偏 %s dps) ===" % (REAL_BIAS,))

    for calibrated in (False, True):
        _, yaw = run_static(0.98, 60.0, calibrated)
        tag = "校零后" if calibrated else "不校零"
        print("[yaw] 60s %s：%+.2fdeg" % (tag, yaw))

    print()
    compare_alpha()

    print()
    t_settle, err5 = run_step(0.98)
    print("[阶跃] alpha=0.98 到 30deg：%.2fs 内进入 1deg 误差，5s 后残差 %.2fdeg"
          % (t_settle, err5))