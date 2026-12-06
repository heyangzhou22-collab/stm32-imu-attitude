import numpy as np
from PIL import Image, ImageDraw, ImageFont
D=r"D:\STM32\04_数据"
br=np.load(D+r"\_tmp_bright.npy"); att=np.load(D+r"\_tmp_att.npy"); gyr=np.load(D+r"\_tmp_gyr.npy"); seg=np.load(D+r"\_tmp_seg.npy")
W,H=1500,980
img=Image.new("RGB",(W,H),"white"); d=ImageDraw.Draw(img)
F=lambda s: ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",s)
f1,f2,f3=F(30),F(20),F(17)
d.text((40,26),"M6 软同步：视频 LED 标记 与 串口 SYNC 时间戳 对齐结果",font=f1,fill=(20,20,20))
d.text((40,70),"视频 3a1cc44f…mp4（26.03s, 30fps）  +  串口 serial_sync_v5.log（97 样本/秒, 0 错误）",font=f3,fill=(90,90,90))

def panel(y0,h,title,ylab):
    L,R,T,B=110,W-60,y0+40,y0+h-40
    d.rectangle([L,T,R,B],outline=(200,200,200))
    d.text((L-8,y0),title,font=f2,fill=(30,30,30))
    d.text((L-70,T-6),ylab,font=f3,fill=(80,80,80))
    return L,R,T,B
def xticks(L,R,T,B,lo,hi,step,unit="s"):
    v=lo
    while v<=hi+1e-9:
        x=L+(v-lo)/(hi-lo)*(R-L)
        d.line([x,B,x,B+6],fill=(120,120,120),width=1)
        d.text((x-12,B+10),"%.0f"%v,font=f3,fill=(80,80,80))
        d.line([x,T,x,B],fill=(238,238,238),width=1)
        v+=step
    d.text((R-40,B+34),"视频时间 / s",font=f3,fill=(80,80,80))

xmax=26.0
# --- Panel 1: 亮度 ---
L,R,T,B=panel(110,330,"① 视频亮度曲线（板区）— LED 灯亮时自动曝光收紧，画面整体变暗","灰度")
t=br[:,0]; y=br[:,1]
for s0,du in seg:
    x1=L+s0/xmax*(R-L); x2=L+(s0+du)/xmax*(R-L)
    d.rectangle([x1,T,x2,B],fill=(255,236,214))
lo,hi=y.min()-2,y.max()+2
pts=[(L+t[i]/xmax*(R-L), B-(y[i]-lo)/(hi-lo)*(B-T)) for i in range(len(t))]
d.line(pts,fill=(230,120,40),width=2)
for i,(s0,du) in enumerate(seg):
    x=L+s0/xmax*(R-L)
    idn="SYNC 86" if i==0 else "SYNC 87"
    tv="t=870000 ms" if i==0 else "t=880001 ms"
    d.line([x,T,x,B],fill=(210,60,40),width=2)
    d.text((x+6,T+8),idn+"  "+tv,font=f3,fill=(190,50,30))
    d.text((x+6,T+34),"亮 3.00 s",font=f3,fill=(190,50,30))
xticks(L,R,T,B,0,xmax,5)
# --- Panel 2: 姿态 ---
L2,R2,T2,B2=panel(470,300,"② 同一时间轴上的姿态输出（10 Hz），红虚线为 LED 亮段起止","角度 / °")
ta=att[:,0]; roll=att[:,1]; pitch=att[:,2]
for s0,du in seg:
    for xx in (s0,s0+du):
        x=L2+xx/xmax*(R2-L2); d.line([x,T2,x,B2],fill=(210,60,40),width=1)
def plot(v,color,off):
    lo2,hi2=v.min()-1,v.max()+1
    pts=[(L2+ta[i]/xmax*(R2-L2), B2-(v[i]-lo2)/(hi2-lo2)*(B2-T2)) for i in range(len(v))]
    d.line(pts,fill=color,width=2)
    d.text((R2-120,T2+6+off*22),".",font=f3,fill=color)
plot(pitch,(30,90,200),0); plot(roll,(200,60,140),1)
d.text((R2-108,T2+6),"pitch",font=f3,fill=(30,90,200))
d.text((R2-108,T2+28),"roll",font=f3,fill=(200,60,140))
d.text((L2+6,T2+6),"pitch %.1f 到 %.1f 度   roll %.1f 到 %.1f 度"%(pitch.min(),pitch.max(),roll.min(),roll.max()),font=f3,fill=(70,70,70))
xticks(L2,R2,T2,B2,0,xmax,5)
# --- Panel 3: 陀螺 ---
L3,R3,T3,B3=panel(800,150,"③ 陀螺模长（100 Hz）— 本段几乎静止，只有手抖","LSB")
tg=gyr[:,0]; gm=gyr[:,1]
for s0,du in seg:
    x1=L3+s0/xmax*(R3-L3); x2=L3+(s0+du)/xmax*(R3-L3)
    d.rectangle([x1,T3,x2,B3],fill=(255,236,214))
lo3,hi3=0,max(gm.max(),100)
pts=[(L3+tg[i]/xmax*(R3-L3), B3-gm[i]/hi3*(B3-T3)) for i in range(len(tg))]
d.line(pts,fill=(60,140,60),width=1)
xticks(L3,R3,T3,B3,0,xmax,5)
d.text((L3-46,T3+2),"%.0f"%hi3,font=f3,fill=(80,80,80))
d.text((40,952),"偏移：视频 t=0  →  MCU 864733 ms（墙钟 17:22:21.55）    两次亮段反算偏差 1 ms    窗口内 IMU 2514 样本 / 96.6 样本每秒",font=f3,fill=(70,70,70))
img.save(D+r"\fig_sync_align.png"); print("saved")
