import re, subprocess, numpy as np
from PIL import Image, ImageDraw, ImageFont
LOG=r"D:\STM32\04_数据\serial_sync_v5.log"
VID=r"D:\STM32\04_数据\3a1cc44f62f9cde56b160368a6bb60c6.mp4"
FF=r"E:\PYTHON\Lib\site-packages\imageio_ffmpeg\binaries\ffmpeg-win-x86_64-v9.0.2.exe"
raw=open(LOG,'rb').read().decode('utf-8',errors='ignore'); lines=raw.split('\r\n')
an=[]
for i,l in enumerate(lines):
    m=re.match(r'SYNC (\d+) t=(\d+)',l.strip())
    if m: an.append((i,int(m.group(2))))
pre=[a for a in an if 850000<a[1]<970000]
k,b=np.polyfit([a[0] for a in pre],[a[1] for a in pre],1)
pat=re.compile(r'^a=\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s+g=\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*$')
T=[];G=[]
for i,l in enumerate(lines):
    m=pat.match(l.strip())
    if m: T.append(k*i+b); G.append((int(m.group(4)),int(m.group(5)),int(m.group(6))))
T=np.array(T); G=np.array(G,float)
patA=re.compile(r'roll =\s*([-+0-9.]+)\s+pitch =\s*([-+0-9.]+)\s+yaw =\s*([-+0-9.]+)')
TA=[];A=[]
for i,l in enumerate(lines):
    m=patA.search(l)
    if m: TA.append(k*i+b); A.append((float(m.group(1)),float(m.group(2)),float(m.group(3))))
TA=np.array(TA); A=np.array(A)
# 视频亮度
W,H=640,272; FSG=W*H
p=subprocess.Popen([FF,'-hide_banner','-loglevel','error','-i',VID,'-vf',f'scale={W}:{H}','-f','rawvideo','-pix_fmt','gray','-'],stdout=subprocess.PIPE)
fr=[]
while True:
    bb=p.stdout.read(FSG)
    if len(bb)<FSG: break
    fr.append(np.frombuffer(bb,dtype=np.uint8).reshape(H,W).astype(np.float32))
p.stdout.close(); p.wait()
a=np.stack(fr); N=len(a); vt=np.arange(N)/30.0
bright=a[:,180:500,180:330].mean(axis=(1,2))
thr=(np.percentile(bright,75)+np.percentile(bright,25))/2
st=bright>thr
eds=[(vt[i],'down' if not st[i] else 'up') for i in range(1,N) if st[i]!=st[i-1]]
longs=[(eds[i][0],eds[i+1][0]-eds[i][0]) for i in range(len(eds)-1) if eds[i][1]=='down' and eds[i+1][0]-eds[i][0]>1.2]
print("LED亮段(视频内)：",["%.2f 长%.2fs"%(x,d) for x,d in longs])
# 偏移：第一个亮段起点 = SYNC 86 / t=870000
V0=870000-longs[0][0]*1000
print("视频起点 MCU = %.0f ms"%V0)
for i,(s0,d) in enumerate(longs):
    idx=[x[1] for x in an if 850000<x[1]<970000]
    print("  亮段%d: 视频%.2fs -> MCU %.0f ms  对应 SYNC %s"%(i+1,s0,V0+s0*1000,[str(x[1]) for x in an if abs(x[1]-(V0+s0*1000))<1500]))
# 采样率
seg=(T>=V0)&(T<=V0+N/30.0*1000)
print("窗口内 IMU 样本 %d 条, 平均 %.1f /s"%(seg.sum(),seg.sum()/(N/30.0)))
np.savetxt(r"D:\STM32\04_数据\sync_align.csv",
  np.column_stack([np.arange(N)/30.0,bright]), delimiter=',',header='video_s,bright',comments='')
np.save(r"D:\STM32\04_数据\_tmp_bright.npy", np.column_stack([vt,bright]))
np.save(r"D:\STM32\04_数据\_tmp_att.npy", np.column_stack([(TA-V0)/1000.0,A]))
np.save(r"D:\STM32\04_数据\_tmp_gyr.npy", np.column_stack([(T-V0)/1000.0,np.linalg.norm(G,axis=1)]))
np.save(r"D:\STM32\04_数据\_tmp_seg.npy", np.array(longs))
