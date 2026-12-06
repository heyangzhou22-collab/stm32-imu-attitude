# -*- coding: utf-8 -*-
import io, numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC=r"D:\STM32\04_数据\serial_20261206_180751_sync.csv"
OUT=r"D:\STM32\04_数据\fig_clock_600s.png"
F=lambda s: ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",s)

rows=[]
for ln in io.open(SRC,'r',encoding='utf-8-sig'):
    p=ln.strip().split(',')
    if len(p)==3 and p[0]!='wall_unix_ms':
        rows.append((float(p[0]),int(p[1]),int(p[2])))
w=np.array([r[0] for r in rows]); t=np.array([r[2] for r in rows],dtype=float)
w-=w[0]; t-=t[0]
el=w/1000.0                       # 墙钟秒
A=np.vstack([w,np.ones_like(w)]).T
slope,inter=np.linalg.lstsq(A,t,rcond=None)[0]
hz=slope*1000.0
res=t-(A@[slope,inter])

# 每段（10s）实测频率
dw=np.diff(w); dt=np.diff(t)
hz_seg=dt/dw*1000.0

W,H=1360,900
img=Image.new('RGB',(W,H),(255,255,255))
d=ImageDraw.Draw(img)
f1,f2,f3=F(30),F(20),F(16)
d.text((40,24),"M3 定时器时钟误差：用 PC 墙钟当外部参考（600 秒长采）",font=f1,fill=(20,20,20))
d.text((40,66),"串口 SYNC 行带 MCU 毫秒，采集脚本同时记录它到达 PC 的时刻（60 个锚点，跨度 590 s）",font=f3,fill=(90,90,90))

def panel(y0,y1,title,ylab):
    L,R,T,B=110,W-40,y0,y1
    d.rectangle([L,T,R,B],outline=(200,200,200))
    d.text((L,T-28),title,font=f2,fill=(30,30,30))
    d.text((L-98,(T+B)//2-10),ylab,font=f3,fill=(80,80,80))
    return L,R,T,B

# 上：每 10 秒区间频率
L,R,T,B=panel(120,400,"① 每 10 秒区间的实测频率（1000 Hz 参考线 ±0.1% 带）","Hz")
lo,hi=999.0,1001.0
def X(x): return L+(x-el[0])/(el[-1]-el[0])*(R-L)
def Y1(v): return B-(v-lo)/(hi-lo)*(B-T)
d.rectangle([L,Y1(1001),R,Y1(999)],fill=(240,246,240))
d.line([L,Y1(1000),R,Y1(1000)],fill=(60,140,80),width=2)
xs=X(el[1:]); ys=Y1(hz_seg)
for i in range(len(xs)): d.ellipse([xs[i]-3,ys[i]-3,xs[i]+3,ys[i]+3],fill=(40,90,190))
for v in (999,999.5,1000,1000.5,1001):
    d.line([L,Y1(v),L-6,Y1(v)],fill=(180,180,180))
    d.text((L-52,Y1(v)-9),"%.1f"%v,font=f3,fill=(110,110,110))
d.text((R-150,Y1(1000)-26),"1000 Hz",font=f3,fill=(60,140,80))
d.text((L+10,T+8),"均值 %.3f Hz，最大偏离 %.2f Hz"%(hz_seg.mean(),np.abs(hz_seg-1000).max()),font=f3,fill=(40,90,190))

# 下：累计时间偏差
L,R,T,B=panel(470,730,"② 累计时间偏差（MCU 毫秒 − 墙钟毫秒，理想应恒为 0）","ms")
dev=t-w
lo2,hi2=dev.min()-2,dev.max()+2
def Y2(v): return B-(v-lo2)/(hi2-lo2)*(B-T)
d.line([L,Y2(0),R,Y2(0)],fill=(200,120,120),width=1)
xs=X(el); ys=Y2(dev)
for i in range(len(xs)): d.ellipse([xs[i]-2.5,ys[i]-2.5,xs[i]+2.5,ys[i]+2.5],fill=(200,80,60))
for k in range(5):
    vv=lo2+(hi2-lo2)*k/4
    d.line([L,Y2(vv),L-6,Y2(vv)],fill=(180,180,180))
    d.text((L-58,Y2(vv)-9),("%+.0f" % vv) if abs(vv)>0.6 else "0",font=f3,fill=(110,110,110))
d.text((L+10,T+8),"590 s 累计偏差 %+.1f ms；斜率 %+.0f ppm（每小时 %+.2f s）" %((hz/1000-1)*el[-1]*1000.0,(hz/1000-1)*1e6,(hz/1000-1)*3600),font=f3,fill=(200,80,60))

for x in [L,R]:
    pass
d.text((L,T-0),"",font=f3,fill=(0,0,0))
# x 轴刻度
for k in range(7):
    xx=el[0]+(el[-1]-el[0])*k/6
    px=X(xx)
    d.line([px,730,px,736],fill=(180,180,180))
    d.text((px-16,740),"%.0f"%(xx/60),font=f3,fill=(110,110,110))
d.text((W//2-30,766),"墙钟时间 / 分钟",font=f3,fill=(80,80,80))

d.text((40,800),"结论：实测 999.9877 Hz，误差 −0.0012%（−12 ppm），远优于 0.1% 目标；出厂的 8MHz 晶振本身没问题。",font=f3,fill=(30,30,30))
d.text((40,834),"固件里打印的「TIM2 1003~1005 Hz」是测量伪影：每秒才判一次 ≥1000，结构性偏大，均值 1000+轮询周期/2。",font=f3,fill=(150,60,30))

img.save(OUT)
print("saved",OUT)
print("hz=%.4f ppm=%+.1f"%(hz,(hz/1000-1)*1e6))
