@echo off
rem ============================================================
rem  LED_Blink 一键编译（双击即可）
rem  芯片: STM32F103C8T6   工具链: CubeIDE 自带 GNU Arm GCC 13.3
rem ============================================================
setlocal
set TMP=D:\STM32\tmp
set TEMP=D:\STM32\tmp
set MAKE=D:\STM32\CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.make.win32_2.2.0.202409170845\tools\bin\make.exe
cd /d "%~dp0"

if not exist build mkdir build
"%MAKE%" -j8 all
echo.
if exist build\LED_Blink.hex (echo [OK] 生成 build\LED_Blink.hex) else (echo [FAIL] 编译失败，看上面的报错)
pause