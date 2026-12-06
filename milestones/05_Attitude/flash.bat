@echo off
rem ============================================================
rem  把 build\LED_Blink.hex 烧进板子（需要 ST-Link + 4 针 SWD 接线）
rem  接线: 3.3V-3.3V  GND-GND  SWDIO-DIO  SWCLK-CLK
rem ============================================================
setlocal
set CLI=D:\STM32\CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.100.202412061334\tools\bin\STM32_Programmer_CLI.exe
cd /d "%~dp0"

if not exist build\LED_Blink.hex (
  echo [错误] 还没有 build\LED_Blink.hex，请先运行 build.bat
  pause
  exit /b 1
)

"%CLI%" -c port=SWD mode=UR -w build\LED_Blink.hex -v -rst
echo.
echo [完成] 板子上的 PC13 蓝灯应开始 0.5 秒闪一次
pause