param([int]$Seconds=180,[string]$Port='COM11',[string]$Out='')
# 默认输出带时间戳，不再允许默认覆盖历史数据
# （2026-12-06 事故：默认值曾硬编码成 serial_sync_v5.log，一次采集把 M6 主证据日志覆盖了）
if ([string]::IsNullOrWhiteSpace($Out)) {
  $Out = Join-Path 'D:\STM32\04_数据' ('serial_' + (Get-Date -Format 'yyyyMMdd_HHmmss') + '.log')
}
# 显式指定了已存在的文件时自动改名，保留现场
if (Test-Path -LiteralPath $Out) {
  $n = 1
  while (Test-Path -LiteralPath ($Out -replace '\.log$', "_$n.log")) { $n++ }
  $Out = $Out -replace '\.log$', "_$n.log"
}
Write-Host ("-> " + $Out)
$sp = [System.IO.Ports.SerialPort]::new($Port,115200,[System.IO.Ports.Parity]::None,8,[System.IO.Ports.StopBits]::One)
$sp.ReadBufferSize = 65536
$sp.DtrEnable = $false
$sp.RtsEnable = $false
$sp.Open()
$sw = New-Object System.IO.StreamWriter($Out, $false, (New-Object System.Text.UTF8Encoding($false)))
$sw.AutoFlush = $false
$sw.WriteLine("### START " + (Get-Date -Format 'HH:mm:ss.fff'))
$sw.Flush()
$t0 = [Diagnostics.Stopwatch]::StartNew()
$last = 0
$buf = ''
$syncs = New-Object System.Collections.Generic.List[string]
while ($t0.Elapsed.TotalSeconds -lt $Seconds) {
    $s = $sp.ReadExisting()
    if ($s) {
        $sw.Write($s)
        # 逐行切出来找 SYNC 行，记录"到达时刻(PC 墙钟) + MCU 毫秒"
        # 这是 M3 时钟误差唯一的独立外部参考：MCU 自己的计数器不能给自己当尺子
        $buf += $s
        $i = $buf.LastIndexOf("`n")
        if ($i -ge 0) {
            $chunk = $buf.Substring(0, $i)
            $buf = $buf.Substring($i + 1)
            foreach ($ln in $chunk.Split("`n")) {
                $ln = $ln.TrimEnd("`r")
                if ($ln.StartsWith('SYNC ')) {
                    $m = [regex]::Match($ln, '^SYNC (\d+) t=(\d+)')
                    if ($m.Success) {
                        $syncs.Add(([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds().ToString()) + ',' + $m.Groups[1].Value + ',' + $m.Groups[2].Value)
                    }
                }
            }
        }
    }
    if ($t0.ElapsedMilliseconds - $last -ge 200) { $sw.Flush(); $last = $t0.ElapsedMilliseconds }
}
$sw.WriteLine("### END " + (Get-Date -Format 'HH:mm:ss.fff'))
$syncPath = ($Out -replace '\.log$', '_sync.csv')
[IO.File]::WriteAllLines($syncPath, (@('wall_unix_ms,sync_index,mcu_ms') + $syncs), (New-Object System.Text.UTF8Encoding($false)))
Write-Host ("sync 锚点 " + $syncs.Count + " 条 -> " + $syncPath)
$sw.Flush(); $sw.Close()
$sp.Close()
