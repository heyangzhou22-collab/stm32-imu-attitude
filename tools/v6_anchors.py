import subprocess, numpy as np, re
FF=r"E:\PYTHON\Lib\site-packages\imageio_ffmpeg\binaries\ffmpeg-win-x86_64-v9.0.2.exe"
VID=r"D:\STM32\04_数据\a2d349c4f76f47e566e71e068ecf47dd.mp4"
LOG=r"D:\STM32\04_数据\serial_sync_v6.log"
raw=open(LOG,'rb').read().decode('utf-8',errors='ignore'); lines=raw.split('\r\n')
an=[(i,int(re.match(r'SYNC (\d+) t=(\d+)',l.strip()).group(2))) for i,l in enumerate(lines) if re.match(r'SYNC (\d+) t=(\d+)',l.strip())]
print("锚点数=%d  首=%d(idx%d) 末=%d(idx%d)"%(len(an),an[0][1],an[0][0],an[-1][1],an[-1][0]))
for a in an: print("   idx=%6d t=%d"%(a[0],a[1]))
