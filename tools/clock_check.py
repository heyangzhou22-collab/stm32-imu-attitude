# -*- coding: utf-8 -*-
"""M3 时钟误差：用 PC 墙钟给 MCU 当外部参考
原理：SYNC 行带 MCU 毫秒，采集脚本同时记下它到达 PC 的时刻。
     对 (墙钟毫秒, MCU毫秒) 做最小二乘，斜率 = 每秒墙钟走过多少 MCU 毫秒。
     斜率 1000.0 表示零误差；>1000 表示 MCU 走快了。
注意：USB 串口到达时刻有 1~3ms 抖动，但斜率不受单点抖动影响，只看整体倾角。
"""
import sys, io, numpy as np

def load(path):
    rows=[]
    for ln in io.open(path,'r',encoding='utf-8-sig'):
        ln=ln.strip()
        if not ln or ln.startswith('wall'): continue
        p=ln.split(',')
        if len(p)!=3: continue
        rows.append((float(p[0]), int(p[1]), int(p[2])))
    return rows

def main(path):
    r=load(path)
    if len(r)<3:
        print("锚点太少:",len(r)); return
    w=np.array([x[0] for x in r]); t=np.array([x[2] for x in r],dtype=float)
    idx=np.array([x[1] for x in r])
    # 只保留序号连续递增的段（中间若有复位会回退）
    keep=[0]
    for i in range(1,len(idx)):
        if idx[i]==idx[keep[-1]]+1 and t[i]>t[keep[-1]]: keep.append(i)
    w,t=w[keep],t[keep]
    w=w-w[0]; t=t-t[0]
    dur=w[-1]/1000.0
    A=np.vstack([w,np.ones_like(w)]).T
    slope,inter=np.linalg.lstsq(A,t,rcond=None)[0]
    resid=t-(A@[slope,inter])
    # 单纯端点法，做交叉核对
    slope_ep=t[-1]/w[-1]*1000.0
    hz=slope*1000.0     # 斜率是 ms/ms 的比值，乘 1000 得"每秒墙钟对应多少 MCU 毫秒"= Hz（1 tick = 1 ms）
    print("锚点数 %d  跨度 %.1f s"%(len(w),dur))
    print("最小二乘: %.4f Hz   误差 %+.3f %% (%+.0f ppm)"%(hz,(hz/1000.0-1)*100,(hz/1000.0-1)*1e6))
    print("端点法  : %.4f Hz   误差 %+.3f %%"%(slope_ep,(slope_ep/1000.0-1)*100))
    print("残差 RMS %.2f ms  max|res| %.2f ms"%(np.sqrt((resid**2).mean()),np.abs(resid).max()))
    print("累计偏差: 每小时 %+.2f s，每天 %+.1f s"%((hz/1000.0-1)*3600,(hz/1000.0-1)*86400))
    ok = abs(hz/1000.0-1) <= 1e-3
    print("结论: %s 0.1%% 目标"%("达标" if ok else "未达标"))

if __name__=='__main__':
    main(sys.argv[1])
